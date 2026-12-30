# NIL-0260: Observe a graph helper after it returns

- **Status** Implemented December 28, 2026.
- **Scope** The POSIX interpreter's inherited live socket.

## Context

A drawing routine can call a helper to calculate a row and pass its
result to another function. At a probe in that function the helper
has already returned. The [suspended caller](NIL-0258-caller-arithmetic.md)
still has the result but the helper's operands have left the stack.
Another invocation of the same function can use different inputs.
Calling it again may repeat effects or advance a frame.

## Decision

Require `--live-probe-arithmetic` before enabling the optional
`--live-probe-returns` mode and confirm `ready.probe_returns` as true.
Only while a probe is armed, use the existing instruction boundary to
track at most 64 active frames. On entry check that a direct graph
CALL reached the named function's entry label. Copy a typed numeric
result and up to 32 visible numeric bindings at the graph RET. Confirm
that the stack dropped one level and execution resumed immediately
after that CALL before publishing the record to its owning frame.
Keep only scalar copies and indices into the accepted image.

Each activation retains the eight most recent distinct observable
call sites. Starting another call at the same site invalidates the
previous result before dispatch, even if the new call cannot provide
evidence. Discard records when the frame exits. Clear the history at
a fault dispatch, a stack beyond the inspection bound, a rerun or
an accepted reload. A rejected edit preserves the current image.

Emit `caller_returns` parallel to `caller_numbers`, nearest caller first.
Each row lists newest completions first. A record contains the caller's
`line`, the callee's `file` and `return_line`, its scalar `value` and
the visible binding map `numbers`. Both locations must be graph sites.
Use the numeric types and name limit from NIL-0258. Limit all rows
together to 128 KiB of serialized JSON. If the probe would exceed
the watcher's 512 KiB limit, retry with aligned empty rows.

## Tradeoffs

This mode adds work at instruction boundaries and sends private guest
data to the watcher. It does not add instructions or replay calls.
An absent record provides no evidence. Multiple calls can return the
same value. The SDK must match the exact call site and retained result
against the accepted source and the observed consumer. This history
covers direct calls owned by the suspended frames only. It does not
retain the call trees of completed helpers.

## Verification

Build `nilinterpreter` and run `hive.live-wire`, `hive.live-checkpoint`
and `hive.live-tune`. Check two invocations of one loop containing the
same call site, distinct parent and child rows, a rerun and a reload
in the same process, omission of text and Boolean results, whole-valued
doubles, and the record, numeric binding and aggregate byte limits.
Verify that arithmetic-only probes retain their previous wire format.
