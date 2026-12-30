# NIL-0252: Stream visits to a live probe

- **Status** Implemented December 28, 2026.
- **Scope** The POSIX interpreter's inherited live socket.

## Context

One Stillwater frame can draw more than 400 strokes. A late stroke
can change while the first 128 debugger previews and the total count
remain identical. Replaying the frame to fetch more previews would
advance the animation and repeat any other effects of the program.

## Decision

Accept `--live-probe-stream` once with `--live-fd`. It is mutually
exclusive with `--live-probe-hits`, including an explicit limit of one.
Confirm the choice with `ready.probe_stream` set to true. Leave the
default and sampled protocols unchanged.

Use the same instruction binding, bounded previews and run boundaries
as [NIL-0250](NIL-0250-repeated-probes.md). Send each preview as a
numbered `probe` event up to 65,536 visits per run. Continue counting
visits beyond that limit and report the full total in
`waiting.probe_count`. A consumer claiming full coverage must check
the acknowledgement, consecutive one-based hit numbers and equality
between the number received and the final count. A missing boundary or
a count greater than the limit leaves the comparison incomplete.

## Tradeoffs

The interpreter keeps a counter and one preview at a time. A slow
reader can stall VM execution. Each preview adds work and socket
traffic, so elapsed times while streaming include debugging overhead.
The cap bounds preview generation even for long loops. A consumer
can compare only the values visible in the debugger preview.

## Verification

Build the framework's `nilinterpreter` target and run `hive.live-wire`.
Check that a loop of 65,539 visits sends 65,536 previews at one program
counter and reports 65,539. Disable the probe for a rerun, replace the
image with a 130-visit loop and rerun it again. Check that both shorter
runs start at hit one. Reject conflicting or repeated flags and a missing
descriptor. Verify the default and explicit single-hit modes omit the
new fields and a limit of two still reports all 130 visits.
