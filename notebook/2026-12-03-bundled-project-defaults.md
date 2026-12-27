# Execution flags in copied bundles · 3 December 2026

Edition 2026 requires strict bounds after the executable leaves its project.
The compiler’s `--bundle-strict-bounds` writes a version 2 trailer with the
`NYBNDL02` marker. Validate payload length and reject unknown flags before
executing. Ordinary bundles retain the `NYBUNDLE` layout. The underlying
NIL encodings are unchanged.

Test both editions after copying to an isolated directory. Equal modification
times once hid a stale executable. Remove only the fixture’s own destination
before installing the next copy.

---

Source record · NIL Framework `22516aa` · `notebook/2026-12-03-bundled-project-defaults.md`
