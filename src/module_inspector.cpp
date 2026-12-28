#include "module_inspector.hpp"
#include "nil_inspection.hpp"
#include "nil_loader.hpp"
#include "secure_file_io.hpp"
#include "secure_workspace_mutation.hpp"
#include "../../common/strict_json.hpp"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <map>
#include <sstream>
#include <string_view>

#ifdef __linux__
#include <fcntl.h>
#endif

namespace ny {
namespace {
constexpr std::size_t inspection_budget = 16 * 1024 * 1024;
constexpr std::size_t maximum_functions = 5000;
constexpr std::size_t maximum_instructions = 50000;
constexpr std::size_t maximum_source_lookups = 1024;

bool has_suffix(const std::string &path, std::initializer_list<std::string_view> suffixes) {
  const auto dot = path.find_last_of('.');
  if (dot == std::string::npos) return false;
  auto extension = path.substr(dot);
  for (char &ch : extension)
    if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
  return std::find(suffixes.begin(), suffixes.end(), extension) != suffixes.end();
}

class Report {
public:
  Report &append(std::string_view text) {
    if (text.size() > inspection_budget - output_.size())
      throw std::runtime_error("NIL inspection report exceeds 16 MiB");
    output_.append(text);
    return *this;
  }

  Report &string(const std::string &text) {
    nil::detail::valid_utf8(text);
    return append(nil::detail::quote(text));
  }

  Report &number(std::int64_t value) { return append(std::to_string(value)); }
  Report &boolean(bool value) { return append(value ? "true" : "false"); }

  template <typename Range, typename Write>
  Report &array(const Range &values, Write write) {
    append("[");
    bool first = true;
    for (const auto &value : values) {
      if (!first) append(",");
      first = false;
      write(value);
    }
    return append("]");
  }

  Report &strings(const std::vector<std::string> &values) {
    return array(values, [&](const auto &value) { string(value); });
  }

  const std::string &output() const { return output_; }

private:
  std::string output_;
};

bool is_utf8(const std::string &value) {
  try {
    nil::detail::valid_utf8(value);
    return true;
  } catch (const std::runtime_error &) {
    return false;
  }
}

std::string hex(const std::string &value) {
  constexpr char digits[] = "0123456789abcdef";
  std::string result;
  result.reserve(value.size() * 2);
  for (unsigned char byte : value) {
    result.push_back(digits[byte >> 4]);
    result.push_back(digits[byte & 15]);
  }
  return result;
}

class SourceLinks {
public:
  SourceLinks(const std::string &root, const std::string &identity) : prefix_(root) {
    if (prefix_.back() != '/') prefix_ += '/';
#ifdef __linux__
    const char *reason = nullptr;
    directory_ = detail::workspace::open_verified_root(root, identity, reason);
    if (!directory_) throw std::runtime_error(reason ? reason : "cannot reopen workspace");
#else
    (void)identity;
#endif
  }

  std::string lookup(const std::string &source) {
    const auto known = links_.find(source);
    if (known != links_.end()) return known->second;
    if (links_.size() >= maximum_source_lookups) {
      limited_ = true;
      return {};
    }
    return links_.emplace(source, verified(source)).first->second;
  }

  bool limited() const { return limited_; }

private:
  std::string verified(const std::string &source) const {
#ifdef __linux__
    if (source.empty() || !has_suffix(source, {".ny", ".mat", ".matrix"}))
      return {};
    auto relative = source;
    if (source.front() == '/') {
      if (source.compare(0, prefix_.size(), prefix_) != 0) return {};
      relative.erase(0, prefix_.size());
    }
    while (relative.compare(0, 2, "./") == 0) relative.erase(0, 2);
    const auto components = detail::workspace::path_components(relative);
    if (!components || components->empty()) return {};
    const auto parent = detail::workspace::walk_directory(
        directory_.get(), *components, components->size() - 1);
    struct stat status {};
    if (parent && ::fstatat(parent.get(), components->back().c_str(), &status,
                           AT_SYMLINK_NOFOLLOW) == 0 &&
        S_ISREG(status.st_mode) && status.st_nlink == 1 &&
        detail::workspace::directory_still_reached(
            directory_.get(), *components, components->size() - 1, parent.get()))
      return relative;
#else
    (void)source;
#endif
    return {};
  }

  std::string prefix_;
#ifdef __linux__
  detail::workspace::WorkspaceFd directory_;
#endif
  std::map<std::string, std::string> links_;
  bool limited_ = false;
};

void instruction_json(Report &report, const nil_instruction &instruction,
                      std::size_t offset, SourceLinks &links) {
  report.append("{\"offset\":").number(offset)
      .append(",\"opcode\":").string(instruction.opname)
      .append(",\"operands\":").strings(instruction.args)
      .append(",\"debugLine\":").number(instruction.debug_line);
  if (!instruction.source_file.empty()) {
    report.append(",\"source\":{\"path\":").string(instruction.source_file)
        .append(",\"line\":").number(instruction.debug_line);
    if (instruction.debug_line > 0) {
      const auto workspace_path = links.lookup(instruction.source_file);
      if (!workspace_path.empty())
        report.append(",\"workspacePath\":").string(workspace_path);
    }
    report.append("},\"locals\":").array(instruction.debug_locals, [&](const auto &local) {
      report.append("{\"name\":").string(local.name)
          .append(",\"storage\":").string(local.storage).append(",\"type\":").string(local.type)
          .append(",\"depth\":").number(local.scope_depth).append("}");
    });
  }
  report.append("}");
}

void function_json(Report &report, const nil_function &function, SourceLinks &links) {
  report.append("{\"name\":").string(function.name)
      .append(",\"parameters\":").strings(function.params)
      .append(",\"generics\":").strings(function.generic_params)
      .append(",\"returnType\":").string(function.return_type)
      .append(",\"inline\":").boolean(function.is_inline)
      .append(",\"test\":").boolean(function.is_test)
      .append(",\"declarationLine\":").number(function.source_line)
      .append(",\"annotations\":").strings(function.annotations)
      .append(",\"instructions\":");
  std::size_t offset = 0;
  report.array(function.body, [&](const auto &instruction) {
    instruction_json(report, instruction, offset++, links);
  }).append("}");
}

void type_header(Report &report, std::string_view kind, const std::string &name) {
  report.append("{\"kind\":\"").append(kind).append("\",\"name\":").string(name)
      .append(",\"members\":");
}

void type_member(Report &report, const std::string &name, const std::string &type) {
  report.append("{\"name\":").string(name).append(",\"type\":").string(type).append("}");
}

void types_json(Report &report, const nil_module &module) {
  report.append("[");
  bool first = true;
  const auto begin_type = [&](std::string_view kind, const std::string &name) {
    if (!first) report.append(",");
    first = false;
    type_header(report, kind, name);
  };
  for (const auto &type : module.structs) {
    begin_type("struct", type.name);
    report.array(type.fields, [&](const auto &field) {
      type_member(report, field.first, field.second);
    }).append("}");
  }
  for (const auto &type : module.enums) {
    begin_type("enum", type.name);
    report.array(type.variants, [&](const auto &variant) {
      type_member(report, variant.name, variant.associated_type);
    }).append("}");
  }
  for (const auto &type : module.classes) {
    begin_type("class", type.name);
    report.append("[],\"abstract\":").boolean(type.is_abstract)
        .append(",\"bases\":").strings(type.bases)
        .append(",\"methods\":").array(type.methods, [&](const auto &method) {
      report.append("{\"name\":").string(method.name)
          .append(",\"implementation\":").string(method.implementation)
          .append(",\"receiverType\":").string(method.receiver_type)
          .append(",\"returnType\":").string(method.return_type)
          .append(",\"virtual\":").boolean(method.is_virtual)
          .append(",\"abstract\":").boolean(method.is_abstract)
          .append(",\"parameters\":").strings(method.parameter_types).append("}");
    }).append("}");
  }
  report.append("]");
}

Report inspect(const detail::RootedFileSnapshot &snapshot, const std::string &path, SourceLinks &links) {
  const auto size = snapshot.bytes.size();
  if (size == 0) throw std::runtime_error("choose a nonempty NIL module up to 16 MiB");
  const bool legacy = size >= 4 && std::memcmp(snapshot.bytes.data(), "MIL\0", 4) == 0;
  const bool binary = legacy || (size >= 4 && std::memcmp(snapshot.bytes.data(), "NIL\0", 4) == 0);
  std::string contents(snapshot.bytes.begin(), snapshot.bytes.end());
  if (!binary && (contents.find('\0') != std::string::npos || !is_utf8(contents)))
    throw std::runtime_error("expected UTF-8 text or a binary NIL module");
  std::istringstream input(std::move(contents));
  std::uint32_t version = 0, flags = 0;
  const auto module = binary ? parseBinaryNilInspection(input, version, flags)
                             : parseTextNilModule(input);
  if (module->module_name.empty() && module->functions.empty() && module->structs.empty() &&
      module->enums.empty() && module->classes.empty() && module->string_constants.empty())
    throw std::runtime_error("file has no NIL module records");
  if (module->functions.size() > maximum_functions)
    throw std::runtime_error("NIL module exceeds the 5,000-function inspection limit");

  std::size_t instruction_count = 0;
  bool debug = false;
  for (const auto &function : module->functions) {
    instruction_count += function.body.size();
    debug = debug || std::any_of(function.body.begin(), function.body.end(),
                                 [](const auto &item) { return !item.source_file.empty(); });
  }
  if (instruction_count > maximum_instructions)
    throw std::runtime_error("NIL module exceeds the 50,000-instruction inspection limit");

  Report report;
  report.append("{\"path\":").string(path).append(",\"modified\":").number(snapshot.modified_ms)
      .append(",\"format\":").string(binary ? "binary" : "text").append(",\"version\":");
  if (binary) report.number(version);
  else report.append("null");
  report.append(",\"flags\":").number(flags).append(",\"byteLength\":").number(size)
      .append(",\"moduleName\":").string(module->module_name)
      .append(",\"library\":").boolean(module->is_library)
      .append(",\"debugInfo\":").boolean(debug)
      .append(",\"functions\":").array(module->functions, [&](const auto &function) {
        function_json(report, function, links);
      }).append(",\"constants\":").array(module->string_constants, [&](const auto &constant) {
        const bool utf8 = is_utf8(constant.second);
        report.append("{\"name\":").string(constant.first).append(",\"value\":")
            .string(utf8 ? constant.second : hex(constant.second))
            .append(",\"byteLength\":").number(constant.second.size())
            .append(",\"encoding\":").string(utf8 ? "utf8" : "hex").append("}");
      }).append(",\"types\":");
  types_json(report, *module);
  report.append(",\"tests\":").strings(module->tests)
      .append(",\"embeddedSources\":").array(module->embedded_sources, [&](const auto &source) {
        report.append("{\"path\":").string(source.path)
            .append(",\"byteLength\":").number(source.contents.size()).append("}");
      }).append(",\"dependencies\":").strings(module->dependencies);
  std::vector<std::string> warnings{
      "Structural inspection only; compiler and runtime validation remain authoritative."};
  if (legacy)
    warnings.push_back("Legacy MIL binary identity; records are decoded using the NIL layout.");
  if (module->is_library)
    warnings.push_back("Library source interfaces are metadata; inspection does not extract or execute them.");
  if (!debug)
    warnings.push_back("No source map is present. Rebuild with --debug-info for source navigation; instruction line hints alone are not source locations.");
  if (links.limited())
    warnings.push_back("Source navigation is limited to the first 1,024 distinct workspace source paths. All source-map metadata remains visible.");
  report.append(",\"warnings\":").strings(warnings).append("}\n");
  return report;
}
} // namespace

int inspect_module_cli(int argc, char *argv[]) {
  try {
    if (argc != 7 || std::string_view(argv[3]) != "--workspace-root" ||
        std::string_view(argv[5]) != "--workspace-root-identity")
      throw std::runtime_error("use --inspect-module RELATIVE --workspace-root ABSOLUTE --workspace-root-identity TOKEN");
    const std::string path = argv[2];
    const std::string root = argv[4];
    const std::string identity = argv[6];
    if (!has_suffix(path, {".nil"}))
      throw std::runtime_error("choose a .nil module inside the workspace");
    const auto snapshot = detail::read_verified_rooted_snapshot_utf8(
        root, identity, path, inspection_budget);
    if (!snapshot.ok) throw std::runtime_error(snapshot.error);
    SourceLinks links(root, identity);
    const auto report = inspect(snapshot, path, links);
    std::cout << report.output();
    return std::cout ? 0 : 1;
  } catch (const std::exception &error) {
    std::cerr << "Cannot inspect NIL: " << error.what() << '\n';
    return 1;
  }
}
} // namespace ny
