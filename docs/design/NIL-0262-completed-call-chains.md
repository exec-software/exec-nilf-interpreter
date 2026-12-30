# NIL-0262: Follow chains of completed graph calls

- **Status** Implemented December 29, 2026.
- **Scope** The POSIX interpreter's inherited live socket.

## Context

Suppose a drawing routine calls `shade`, then passes its result to a
probed function. The [completed call observations](NIL-0260-completed-probe-calls.md)
give us the operands visible when `shade` returned. If `shade` computed
an operand by calling `mix`, the inputs to that particular invocation
of `mix` are gone. A second call to `shade` may have used different
inputs, even if both returned the same number.

## Decision

Accept one optional `--live-return-depth N` with `--live-probe-returns`.
Require an integer from 2 through 8 and acknowledge it in
`ready.return_depth`. Count the direct completed call as level one.
`--live-caller-depth` independently limits the suspended call sites
visible at the probe. Omitting the new option preserves the original
single-level format, with no `return_depth` or `children` fields.

At a numeric graph RET, move the activation's completed calls into
the staged return record. Publish the record to its caller only on a
verified return to the instruction following the direct CALL. Reusing
a call site retires its entire old record before dispatch. Keep the
existing resets on fault dispatch, a stack beyond the 64-frame inspection
limit, reruns and accepted reloads.

Each record in a `caller_returns` row now includes `children` in newest
completion order, including an empty array at the depth limit. A
child's `line` identifies a CALL in its parent's `file`. Its own `file`
and `return_line` identify the RET, which may be in another module.
Match the owning activation, site and observed result at each step.

Retain up to eight distinct immediate call sites per activation and
32 records in total beneath each suspended activation, including its
direct returns. Preserve shallower records first, visiting newer
siblings first at each level. Keep up to 32 numeric bindings per
record. Serialize the direct records of all rows before their children
under the shared 128 KiB budget. Keep the existing fallback to aligned
empty rows if the whole probe would exceed 512 KiB.

## Tradeoffs

This mode spends host memory and instruction-boundary time to preserve
the original inputs without running guest code again. The debugger
receives private numeric values. Keep them on the inherited connection.
An empty list can reflect a limit or an unobservable return. It cannot
establish that the helper made no calls.

## Verification

Build `nilinterpreter` and run `hive.live-wire`, `hive.live-checkpoint`
and `hive.live-tune`. The wire test checks option rejection, the old
response shape, two calls through one helper across modules, sibling
order, depth limits of 2 and 8, and the 32-record cap. Its wide numeric
fixture checks that direct records in both suspended callers survive
when the shared byte budget trims children.
