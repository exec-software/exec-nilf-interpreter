# Reserved storage and aggregate arrays · November 2026

Array capacity is observable. Clone reserved storage in a checkpoint and
charge it against the existing byte budget. Only `reserve` and `capacity`
joined the permitted memory-only builtins here. Require a proven array
receiver before dispatch.

Record, enum and nested-array reads cannot invent a default record, variant
or child. Check the exact element identity even on empty arrays. Preserve
scalar default reads and the existing no-op for out-of-range writes with a
valid value. An extracted value keeps shared mutable payloads after a slot
is replaced. Recursive native schema support does not relax the direct-value
validation depth limit or checkpoint restrictions on cycles.

The interpreter stores widened binary32 values but rounds at the same typed
boundaries as native execution.

---

Source record · NIL Framework `22516aa` · `notebook/2026-11-26-language-library-hardening.md`
