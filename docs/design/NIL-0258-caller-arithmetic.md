# NIL-0258: Observe numeric operands in a suspended graph caller

- **Status** Implemented December 28, 2026.
- **Scope** The POSIX interpreter's inherited live socket.

## Context

A [nested call chain](NIL-0256-nested-probe-callers.md) can identify
a helper that adds an offset to a row before calling a drawing
function. The location alone cannot tell whether the incoming row
or the offset changed on that visit. Another run could advance the
animation or choose a different branch.

## Decision

Accept `--live-probe-arithmetic` once with caller streaming and
`--live-caller-depth N` for N from 2 through 8. Confirm the request
with `ready.probe_arithmetic` set to true. Only in this mode add
`caller_numbers` to each probe. Its length equals the number of
verified `ancestors`. It starts at the direct caller and excludes
the outermost observed site. With no verified ancestor it is empty.

During the existing bounded stack walk, associate the CALL instruction
saved by the callee with the suspended caller's locals. Use only
lexically visible bindings of that instruction. Read the maps by
reference while the VM is paused. Discard the references before
execution resumes. End the evidence at the first unverified call.

Each entry is a JSON object. For a `.hvb` site include up to 64
available numeric bindings in debug metadata order. Omit names longer
than 128 UTF-8 bytes. Match the lexical type to the runtime variant.
Fixed-width signed and unsigned integers use the VM's signed 64-bit
storage word. Finite f32 and f64 values use the
[snapshot encoding](NIL-0243-live-f64-snapshots.md). Omit all other
types. A non-Hivemind site contributes an empty object.
In this mode the callee preview uses the same finite-number encoding
so a whole-valued double or negative zero survives the call boundary.
Other modes retain their existing numeric representation.

## Tradeoffs

This adds lookup and transport costs only on request. Numeric
operands can disclose guest data and must stay on the private
debugger connection. An absent name provides no evidence about its
value. The SDK must map numbers to the matching accepted graph and
identify which dependencies actually contributed to an argument.
The interpreter neither infers causes nor evaluates the helper again.

## Verification

Build the framework's `nilinterpreter` target and run `hive.live-wire`,
`hive.live-checkpoint` and `hive.live-tune`. Check distinct operands
on two activations at depths two and three, including generated
graph bindings, i32, i64 and floating-point parameters. Verify
omission of text, booleans, long names and the outermost caller.
Check the 64-binding cap, empty root case, Ny caller across a
reload, invalid switches and unchanged default event shapes.
