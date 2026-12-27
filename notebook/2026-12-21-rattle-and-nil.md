# Direct calls and callback names · 21 December 2026

A text local matching a mangled function name could redirect a direct
call through the callback path. Give the declared target precedence and
preserve the direct-only annotation. A callback constructed from a name
cannot enter a restricted function. Exercise both encodings with the
[loader checks](https://github.com/exec-software/exec-nil-framework/blob/master/tests/nil_loader_tests.cpp).

A local that has never been stored can also fall back to a global. The
effect restriction requires an initializer and checks the intersection
of stored names at each branch destination.

---

Source record · NIL Framework `22516aa` · `notebook/2026-12-21-rattle-and-nil.md`
