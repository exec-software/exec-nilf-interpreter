# NIL-0250: Sample repeated visits to a live probe

- **Status** Implemented December 28, 2026.
- **Scope** The POSIX interpreter's live session and launcher options.

## Context

The first pass through a loop can look correct while later iterations
diverge. Sampling every instruction associated with a source line would
count several steps in a single calculation. Sending previews for every
iteration could also overwhelm the live client.

## Decision

Accept one `--live-probe-hits N` option with `--live-fd`, from 1 to 128.
At the default of one, keep the existing events and stop looking for a
match after the first hit. For larger limits, acknowledge the bound as
`ready.probe_hits`. Bind the first instruction executed at the requested
file and line. Count visits to that program counter during the run and
emit only the first N previews with a one-based `probe.hit`. Report the
complete count as `waiting.probe_count`, including zero for a disabled
or unreached probe. Keep request packets unchanged.

Rebind on accepted startup, rerun or image replacement. An explicit
frame boundary uses the same per-run rule. An inspection or rejected
command leaves the current observations intact.

## Tradeoffs

The counter describes visits to one instruction. Separate paths that
enter the same source line at a different instruction may bypass it.
The binding is local to the run because a replacement can move code.
Repeated sampling adds a program-counter comparison on each later VM
step. Preview creation and socket traffic are bounded by the selected
limit. The count alone cannot reveal how later values changed.

## Verification

Build `nilinterpreter` in the parent framework and run `hive.live-wire`.
Probe an arithmetic statement in a 130-iteration loop. At limits two
and 128, check consecutive hit numbers, one stable address and a count
of 130. With no option or a limit of one, check for one preview and no
new event fields. Rerun with and without a probe, replace the loop with
a shorter one and check that an animation's next frame restarts hit
numbering. Reject a missing descriptor, duplicate limits and values
outside the accepted range.
