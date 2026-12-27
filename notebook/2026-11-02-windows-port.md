# VM checkpoints and control · November 2026

Capture at an owner-thread instruction boundary. The snapshot includes the
program counter, frames, locals, globals, operand stack, constants, heap,
aliases, ownership, collection state, faults, arguments and settings. Clone
and validate before changing live state. Restoration requires the same VM
and program generation. The recorded bounds were 16 MiB, 65,536 visits and
a depth of 64.

External resources, interop, timing, native and parallel execution, cyclic
direct graphs and GC profiling were outside the supported profile. A
checkpoint provides neither disk persistence nor hot reload.

`--ai-wait` stops before entry. Bounded JSON v1 control requests allow pause,
resume, capture and restore, with all state changes owned by the VM thread.
The initial suites recorded 210 checkpoint and 237 control checks.

---

Source record · NIL Framework `22516aa` · `notebook/2026-11-02-windows-port.md`
