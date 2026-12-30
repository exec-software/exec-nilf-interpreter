#pragma once
// Completed graph calls belong to a particular active frame, not to a
// function. Retain scalar copies and image indices only until that frame exits.
#include "live_controls.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <unordered_map>
#include <variant>
#include <vector>

namespace ny_live {
class ReturnHistory {
  using Json = control::Json;
  using Locals = std::unordered_map<std::string, ny::Value>;
  using Scalar = std::variant<std::int64_t, double>;
  static constexpr size_t max_calls = 8, max_records = 32;

  static bool graph(const ny::Instruction &site) {
    const auto &file = site.source_file;
    return site.line > 0 && file.size() >= 4 && file.size() <= 16384 &&
           file.compare(file.size() - 4, 4, ".hvb") == 0;
  }
  // Booleans and handles can also occupy integer words. Check the declared
  // type as well as the runtime variant before copying a scalar.
  static std::optional<Scalar> scalar(const std::string &type, const ny::Value &value) {
    if (type == "i8" || type == "i16" || type == "i32" || type == "i64" ||
        type == "u8" || type == "u16" || type == "u32" || type == "u64") {
      if (auto *word = std::get_if<std::int64_t>(&value)) return *word;
    } else if (type == "f32" || type == "f64") {
      if (auto *real = std::get_if<double>(&value); real && std::isfinite(*real)) return *real;
    }
    return {};
  }
  static Json encode(const Scalar &value) {
    if (auto *word = std::get_if<std::int64_t>(&value)) return control::number(*word);
    return control::finite_number(std::get<double>(value));
  }
  template<class Save>
  static void observe(const ny::Instruction &site, const Locals &locals, size_t limit, Save save) {
    for (size_t i = 0; i < site.debug_locals.size() && limit; ++i) {
      const auto &binding = site.debug_locals[i];
      if (binding.name.size() > 128) continue;
      const auto it = locals.find(binding.storage);
      if (it == locals.end()) continue;
      if (auto value = scalar(binding.type, it->second); value && save(i, *value)) --limit;
    }
  }

  struct Record {
    size_t call, ret;
    Scalar value;
    std::vector<std::pair<size_t, Scalar>> numbers;
    std::vector<Record> children;
  };
  struct Frame {
    size_t call = SIZE_MAX, entry = 0;
    std::vector<Record> completed;
  };
  std::vector<Frame> frames_;
  size_t previous_ = SIZE_MAX;
  std::optional<Record> pending_;
  const size_t depth_;

  // The incoming record is the newest root. Budget roots first, then
  // their children in the same newest-first order at each level. Trim
  // before moving the new tree into its owner's retained forest.
  void retain(std::vector<Record> &roots, Record &incoming) const {
    if (roots.size() == max_calls) roots.erase(roots.begin());
    if (depth_ > 1) {
      std::array<Record *, max_records> queue;
      size_t used = 0;
      queue[used++] = &incoming;
      for (auto it = roots.rbegin(); it != roots.rend(); ++it) queue[used++] = &*it;
      size_t end = used;
      for (size_t i = 0, level = 1; i < used; ++i) {
        auto &children = queue[i]->children;
        const size_t room = level < depth_ ? max_records - used : 0;
        if (children.size() > room) children.erase(children.begin(), children.end() - room);
        for (auto it = children.rbegin(); it != children.rend(); ++it) queue[used++] = &*it;
        if (i + 1 == end) {
          ++level;
          end = used;
        }
      }
    }
    roots.push_back(std::move(incoming));
  }

public:
  static constexpr size_t max_depth = 64;
  static constexpr size_t record_budget = 128 * 1024 - 32;  // Reserve array delimiters.

  explicit ReturnHistory(size_t depth) : depth_(depth) {}
  size_t depth() const { return depth_; }

  static Json caller_numbers(const ny::Instruction &site, const Locals &locals) {
    auto out = Json::map();
    if (graph(site)) observe(site, locals, 64, [&](size_t i, const Scalar &value) {
      return out.object.emplace(site.debug_locals[i].name, encode(value)).second;
    });
    return out;
  }

  void clear() {
    frames_.clear();
    previous_ = SIZE_MAX;
    pending_.reset();
  }

  void boundary(const ny::VM &vm) {
    const auto depth = vm.getCallDepth(), pc = vm.getPC();
    const auto &program = vm.getProgram();
    if (!depth || depth > max_depth || vm.dispatchingFault() || pc >= program.size()) {
      clear();
      return;
    }
    if (depth != frames_.size()) {
      const auto prior = frames_.size();
      frames_.resize(depth);
      auto &frame = frames_.back();
      if (depth == prior + 1 && previous_ != SIZE_MAX && pc) {
        // CALL saves its own PC. The first instruction reached by a direct
        // call immediately follows the target's function-entry label.
        const auto &call = program[previous_], &label = program[pc - 1];
        if (call.op == ny::Opcode::CALL && call.args.size() == 2 && graph(call) &&
            label.is_function_entry && !label.args.empty() && label.args[0] == call.args[0]) {
          frame.call = previous_;
          frame.entry = pc - 1;
        }
      } else if (depth + 1 == prior && pending_ && pc == pending_->call + 1) {
        retain(frame.completed, *pending_);
      }
    }
    pending_.reset();
    previous_ = pc;
    const auto &ins = program[pc];
    auto &frame = frames_.back();
    if (ins.op == ny::Opcode::CALL && graph(ins)) {
      // Retire the old result before another attempt, even if it faults,
      // dispatches indirectly, or returns something we cannot observe.
      auto &records = frame.completed;
      records.erase(std::remove_if(records.begin(), records.end(), [&](const Record &r) {
        return program[r.call].line == ins.line && program[r.call].source_file == ins.source_file;
      }), records.end());
    } else if (ins.op == ny::Opcode::RET && frame.call != SIZE_MAX && graph(ins) &&
               !vm.getStack().empty() && ins.source_file.find('\0') == std::string::npos &&
               ny::valid_debug_utf8(ins.source_file)) {
      auto value = scalar(program[frame.entry].function_return_type, vm.getStack().back());
      if (!value) return;
      // Stage before RET destroys the locals. Publish only after a normal
      // return to the instruction immediately following the verified call.
      pending_ = Record{frame.call, pc, *value, {}, {}};
      if (depth_ > 1) pending_->children = std::move(frame.completed);
      observe(ins, vm.liveLocals(), 32, [&](size_t i, const Scalar &v) {
        pending_->numbers.emplace_back(i, v);
        return true;
      });
    }
  }

  Json rows(const ny::VM &vm, const ny::Instruction *const *sites, size_t count) const {
    auto out = Json::list();
    out.array.reserve(count);
    const auto &program = vm.getProgram();
    // Charge the empty children list once in the parent. Each appended
    // record below pays for its own serialized bytes and a delimiter.
    size_t remaining = record_budget;
    struct Pending { const Record *record; Json *target; };
    std::vector<Pending> pending;
    auto append = [&](Json &row, const std::vector<Record> &records, const std::string &file) {
      row.array.reserve(records.size());  // Keep queued child lists stable.
      for (auto it = records.rbegin(); it != records.rend(); ++it) {
        const auto &call = program[it->call], &ret = program[it->ret];
        if (call.source_file != file) continue;
        auto item = Json::map(), locals = Json::map();
        item.object["line"] = control::number(call.line);
        item.object["file"] = Json::str(ret.source_file);
        item.object["return_line"] = control::number(ret.line);
        item.object["value"] = encode(it->value);
        for (const auto &[index, value] : it->numbers)
          locals.object.emplace(ret.debug_locals[index].name, encode(value));
        item.object["numbers"] = std::move(locals);
        if (depth_ > 1) item.object["children"] = Json::list();
        const size_t bytes = nil::detail::dump(item).size() + 1;
        if (bytes > remaining) break;
        remaining -= bytes;
        row.array.push_back(std::move(item));
        if (!it->children.empty())
          pending.push_back({&*it, &row.array.back().object.at("children")});
      }
    };
    // Preserve shallow evidence in all suspended callers before giving
    // any one completed helper the remaining event budget.
    for (size_t i = 0; i < count; ++i) {
      out.array.push_back(Json::list());
      const auto distance = i + 1;
      if (distance < frames_.size() && graph(*sites[i]))
        append(out.array.back(), frames_[frames_.size() - 1 - distance].completed, sites[i]->source_file);
    }
    for (size_t i = 0; i < pending.size(); ++i) {
      const auto [record, target] = pending[i];
      append(*target, record->children, program[record->ret].source_file);
    }
    return out;
  }
};
} // namespace ny_live
