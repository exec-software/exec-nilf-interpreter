# NIL-0214: Report elapsed time and heap usage for live frames

- **Status:** Implemented for timed and counts-only live profiling.
- **Scope:** The interpreter's optional `profile_end` event fields.

## Context

An animation needs comparable frame durations and heap readings across
reruns. Summing instruction timings misses untimed work, and allocation
traffic alone cannot show how much data remains on the heap.

## Decision

Record the VM collection count and a steady-clock timestamp after each
accepted start, rerun or image replacement. A rejected command leaves
the current frame intact. Stop the clock at the start of publication,
before scanning the heap or sending profile rows. Use the owner-thread
queries from NIL-0213 to add four numeric fields to `profile_end`.

- `elapsed_ns` measures wall time including the acknowledgment, probes
  and VM execution. It excludes the previous wait and profile publication.
- `live_bytes` and `live_objects` measure logical payload bytes and heap
  blocks at completion, including blocks awaiting collection.
- `collections` counts collections since the accepted frame began.

If the counter goes backwards or saturates, the clock goes backwards,
or a reading exceeds the wire's signed range, omit the group and mark
the profile truncated. Earlier interpreters may omit all four fields.

## Tradeoffs

Both modes read the clock twice per frame and walk the heap once.
Counts-only mode keeps instruction dispatch free of clock reads. The
snapshot does not force a collection or measure peak memory. A slow
probe consumer can affect elapsed time. Unprofiled sessions are unchanged.

## Verification

Package with Djinn and inspect the archive for this decision and
`src/live_profile.hpp`. Build the parent framework with the matching
compiler and run `hive.live-profile` and `hive.live-wire`. Compare timed
and counts-only runs, a collecting frame followed by an idle rerun,
and an accepted replacement. Verify that ordinary live sessions emit
no profile events.
