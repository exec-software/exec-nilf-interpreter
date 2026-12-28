# NIL-0211 · Inspect workspace modules without running them

- **Status:** Implemented in the interpreter source unit
- **Scope:** `exec-nilf-interpreter`, mounted at `nilinterpreter`

## Context

Editors need to show the contents of a compiled module, including libraries
that have no entry point. A debug record may name a file outside the project.
Separately, a launcher can run a sealed copy of a program through a file
descriptor. The descriptor path in a crash report does little to identify the
original artifact once the process exits.

## Decision

Handle `--inspect-module` before normal execution. Read a single verified
snapshot of a relative `.nil` file under the supplied Linux workspace root
and its device and inode identity. Use the framework's text and binary readers
to produce a JSON report. Include functions, instructions, constants, types
and source metadata. Report only paths and sizes for embedded sources.

Keep the recorded source path for display. Add a separate `workspacePath`
only for a verified regular Ny or Matrix source file inside the workspace.
Limit input and output to 16 MiB each, functions to 5,000, instructions to
50,000 and source lookups to 1,024 distinct paths. Reaching the lookup limit
adds a warning and leaves the remaining metadata available.

For execution, accept `--program-path` as the logical name used for the
crash report's filename and program field. Escape line breaks in that field.
The positional input still selects the bytes to run.

## Tradeoffs

Inspection depends on the framework's verified workspace operations and a
matching module reader. Large modules can exceed the reporting limits.
Successful inspection establishes structure only. The compiler and VM still
decide whether the program is valid. Consumers must treat recorded paths and
constant values as potentially private program data.

## Verification

In a matching Linux framework build with testing enabled, build
`nilcompiler`, `nilinterpreter` and `nilbuild`. Run the following from the
framework root.

```sh
ctest --test-dir build --output-on-failure --no-tests=error \
  -R '^(nil\.module-inspection|nilbuild\.workspace-standalone-file-contract)$'
```

Check that libraries can be inspected, external and linked sources have no
navigation target, and a stale workspace identity fails without a partial
report. A fault from a sealed program should name the original artifact.
