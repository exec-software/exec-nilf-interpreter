# NIL-0256: Follow nested calls in one streamed probe

- **Status** Implemented December 28, 2026.
- **Scope** The POSIX interpreter's inherited live socket.

## Context

A helper can forward an argument unchanged from several different
callers. The [direct site](NIL-0254-live-probe-caller.md) identifies
the helper, but finding which caller supplied the value requires
evidence from that same visit. Replaying a frame could advance the
guest or take a different branch.

## Decision

Accept `--live-caller-depth N` once, with an integer from 2 through 8,
alongside `--live-probe-caller`, `--live-probe-stream` and `--live-fd`.
Confirm N in `ready.caller_depth`. Each probe keeps its original
`caller` and adds `ancestors`, an array of up to N − 1 more sites,
nearest first. Every site has exactly `file` and `line`. Without
the depth flag, omit both new fields.

Use one bounded visit of the active stack per hit. Keep at most
eight instruction pointers until the end of that observation.
Require each saved return PC to identify a direct call to the
corresponding active function. Stop at the first missing, indirect
or invalid site. A null caller always has an empty ancestor list.
Read locations from the current image, including after hot reload.
No caller locals, function names or addresses are sent.

## Tradeoffs

Additional paths increase traffic and may disclose private source
locations. Share the existing 16 KiB raw path budget across all sites.
Stop before exceeding it. A short chain can mean the root was reached
or evidence ended. More than 64 active frames or 16,384 active locals
still disables the whole observation of callers. The original probe
values remain available. An observed call chain alone cannot identify
which input changed.

## Verification

Build the framework's `nilinterpreter` target and run `hive.live-wire`.
Check two Hivemind calls with a common outer site. Move a Ny call and
its ancestor by one line on reload. Verify nearest-first order, repeated
recursive sites, both depth bounds, root probes and a direct call
inside an indirect callback. Check that deep recursion yields no sites
and the next shallow visit recovers. Reject invalid depths and missing
or duplicate options. Check the original stream and direct-only shapes.
