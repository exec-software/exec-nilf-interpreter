# NIL Interpreter

Run NIL bytecode using the same virtual machine as the compiler.

Use a matching compiler and library set to generate test inputs. Pass unbundled bytecode to the interpreter.

## Inspect a workspace module on Linux

Run this from the workspace root with a compiled `program.nil`. Supply the
absolute root and its device and inode identity. A host that already recorded
the identity when opening the workspace should reuse that value.

```sh
root=$(pwd -P)
identity=$(stat -c '%d:%i' "$root")
nilinterpreter --inspect-module program.nil --workspace-root "$root" \
  --workspace-root-identity "$identity"
```

The interpreter writes a JSON report without running the program. Only use
`workspacePath` for source navigation. A recorded `path` may name an external
file. See the [inspection limits](docs/design/NIL-0221-inspect-workspace-modules.md).

When executing a sealed copy, pass `--program-path PATH` before the input
to identify the original artifact in crash reports.

## Repeat a live probe

On POSIX a launcher with an inherited live socket can pass
`--live-probe-hits N` alongside `--live-fd FD` before the bytecode file.
Choose 1 through 128. The default samples only the first hit. For a
larger limit, the interpreter reports up to N visits to the first
matching instruction in each run. The final `waiting.probe_count`
includes visits beyond that limit. A loop body that runs six times
with a limit of three yields three previews and a count of six.

The [live probe decision](docs/design/NIL-0250-repeated-probes.md)
describes event fields and how probing resets on replay and hot reload.

To compare every visit, select `--live-probe-stream` in place of
`--live-probe-hits N`. Check for `ready.probe_stream` set to true.
Process each numbered preview as it arrives. The interpreter sends at
most 65,536 per run and continues counting through the end of the run.
Only accept a complete comparison when every hit from one through
`waiting.probe_count` arrived in order. See the
[stream protocol](docs/design/NIL-0252-stream-probe-visits.md).

Add `--live-probe-caller` when you also need the immediate call site.
Check for `ready.probe_caller` set to true. Each probe then carries
`caller` with a source `file` and one-based `line`, or `null` when
the VM cannot verify a direct call. For Hivemind, subtract one from
the line to obtain the call's byte offset in the active source image.
See the [caller contract](docs/design/NIL-0254-live-probe-caller.md).

To follow a value through forwarding functions, also pass
`--live-caller-depth N` with N from 2 through 8. Check that
`ready.caller_depth` equals N. Each probe retains `caller` and adds
`ancestors`, an array of up to N − 1 additional locations, nearest
first. The VM stops at the first unverified call. An empty array
means no further verified locations are available. See the
[nested caller limits](docs/design/NIL-0256-nested-probe-callers.md).

To inspect arithmetic in a graph helper, add `--live-probe-arithmetic`
to the nested caller options. Require `ready.probe_arithmetic` set to
true. Each probe's `caller_numbers` contains one numeric binding map
per intermediate caller, nearest first. The outermost site is omitted.
For example, if main calls a helper that calls the probed function,
the sole map belongs to the helper. Keep these guest values private.
See the [operand limits](docs/design/NIL-0258-caller-arithmetic.md).

When the calculation already returned, also pass `--live-probe-returns`
and check that `ready.probe_returns` is true. Each row in `caller_returns`
belongs to the corresponding suspended activation in `caller_numbers`.
Look up the helper by its call `line` and verify the observed `value`
before using its `file`, `return_line` and numeric bindings in `numbers`.
Keep this data on the private debugger connection. See
[completed call limits](docs/design/NIL-0260-completed-probe-calls.md).

If the helper itself called another helper, add `--live-return-depth N`
with N from 2 through 8 and require `ready.return_depth` to match. The
direct return counts as level one. Each record now has a `children`
array, newest first. Resolve each child's call `line` in its parent's
`file`. For example, with depth 2, a completed `shade` can show the
`mix` it called even after both have returned. An empty array can mean
the history was trimmed. See the [chain limits](docs/design/NIL-0262-completed-call-chains.md).

## Component references

- [Engineering notes](notebook/README.md)
- [Floating-point precision in live snapshots](docs/design/NIL-0243-live-f64-snapshots.md)
- [Runtime errors: what a NIL program tells you when it goes wrong](docs/advanced/runtime-errors.md)

## Source package

[NIL Framework](https://github.com/exec-software/exec-nilf) mounts this
unit at `nilinterpreter`. The [Execute project](djinn.nilf-interpreter.nildata) and
[version](version) identify the source archive independently of SDK releases.

With the [Execute starter kit](https://github.com/exec-software/exec) CMake
driver installed, set `DJINN` to its `.execute/djinn.an` launcher. Run these
commands from this repository to inspect the unit and package its sources.

```sh
"$DJINN" inspect --project .
"$DJINN" package --project .
```

Find the archive in `.execute/djinn-void/packages/`. For integration testing,
use a framework checkout that pins this revision. The CMake target is `nilinterpreter`.
Run the following from the framework root with its build prerequisites installed.

```sh
python3 scripts/nilf_units.py verify
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --target nilinterpreter
cmake --build build
ctest --test-dir build --output-on-failure --no-tests=error
```

See the [source packaging decision](docs/design/NIL-0181-version-framework-source-units.md)
for provenance and compatibility checks. Submit source changes here and
update the framework pin in a separate review.

[Contributors](contributors.md) · [MIT license](LICENSE) · [Security](SECURITY.md) · [Support Execute Software on Ko-fi](https://ko-fi.com/execsoftware)
