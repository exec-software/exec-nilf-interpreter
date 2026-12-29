# NIL-0243: Preserve finite f64 values in live snapshots

- **Status** Implemented December 28, 2026.
- **Scope** The interpreter's reply to a named global inspection.

## Context

A live write of `1e16` succeeded, but reading it back ended the session.
Forcing a decimal point at 17 significant digits emitted `10000000000000000.`.
JSON requires a digit after that point. Dropping the point unconditionally
would also allow a reader to interpret `-0` as an integer and lose its sign.

## Decision

Write finite doubles in the classic locale using scientific notation with
one leading digit and `max_digits10 - 1` digits after the decimal point.
Preserve the numeric JSON field and the binary format of state updates.
Keep rejecting nonfinite values.

## Tradeoffs

Short numbers take a few more bytes. Snapshots carry at most 64 fields.
Inspection and replay keep the precision and sign of every finite double
without introducing a second numeric representation for clients to decode.

## Verification

Build the interpreter in the parent framework. Run `hive.live-checkpoint`,
`hive.live-tune` and `hive.live-wire`. Save, overwrite and replay `1e16`,
negative zero, the smallest positive subnormal and the largest finite
double. Compare the hexadecimal values and continue in the same VM.
