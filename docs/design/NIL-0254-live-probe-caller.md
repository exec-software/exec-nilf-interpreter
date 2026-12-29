# NIL-0254: Identify the immediate caller of a streamed probe

- **Status** Implemented December 28, 2026.
- **Scope** The POSIX interpreter's inherited live socket.

## Context

A graph function can run hundreds of times from several different
call sites. When a parameter changes at one visit, its name and the
callee's instruction alone cannot tell a debugger which expression
supplied it. A separate replay could advance a cooperative program.

## Decision

Accept `--live-probe-caller` once with `--live-probe-stream` and
`--live-fd`. Confirm with `ready.probe_caller` set to true. Add
`caller` to each numbered probe only when requested. Its value is
either an object with exactly `file` and `line`, or `null`. Use the
current image's debug source path and one-based source position.
For Hivemind this is the call operation's byte offset plus one.
Resolve that offset against the matching source revision.

Visit active frames by reference, from root to current activation.
The current frame's saved return PC identifies the call instruction
itself because the execution loop increments the PC after return.
Require the instruction to be a direct `CALL` targeting the active
callee. Read the location again on each hit, including after reload.
Keep caller locals, frame names and return addresses off the wire.

## Tradeoffs

Stack inspection adds a bounded walk for each requested visit. A root
frame, callback, method dispatch, unusable debug location, stack over
64 frames or more than 16,384 active locals yields `null`. The original
observation remains available. The location can identify a call in the
checked image. The debugger still needs evidence about which argument
or upstream value changed. Paths may be absolute and belong on the
private session channel.

## Verification

Build the framework's `nilinterpreter` target and run `hive.live-wire`.
Verify two graph calls into one leaf map to distinct offsets in its
immediate caller. A Ny caller moving from line 6 to 7 after reload must
report the new line. A root probe, indirect call and deep recursion
must yield `null`, followed by a correctly identified direct call.
Ordinary streaming must omit both new fields. Reject invalid flag
combinations and keep the [stream limits](NIL-0252-stream-probe-visits.md).
