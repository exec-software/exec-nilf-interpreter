# NIL-0305: Resolve Windows import libraries on case-sensitive hosts

- **Status** Proposed January 1, 2027.
- **Scope** The Windows link step for `nilinterpreter`.

## Context

Cross-compiling the interpreter on Linux with MinGW-w64 reached the final
link and failed to find `-lPsapi` and `-lAdvapi32`. The toolchain installs
`libpsapi.a` and `libadvapi32.a`. On a case-sensitive filesystem the linker
requires the spelling of each installed archive.

## Decision

Use `psapi` and `advapi32` in the existing Windows link list. Both remain
private dependencies of the interpreter.

## Tradeoffs

The lowercase names work with the standard MinGW-w64 layout and ordinary
case-insensitive Windows SDK installations. A custom SDK on a case-sensitive
volume must provide matching import libraries. The interpreter's source,
runtime API and non-Windows link commands stay unchanged.

## Verification

With this unit mounted at `nilinterpreter` in a matching framework tree,
run the following from the framework root with Ninja and the Linux
MinGW-w64 POSIX toolchain. Adjust the target include root to match the
toolchain installation so CMake does not mix in Linux headers. The
large object option accommodates the VM translation unit in a debug build.

```sh
cmake -S nilinterpreter -B build/mingw-vm -G Ninja \
  -DCMAKE_SYSTEM_NAME=Windows -DNIL_ENABLE_LLVM=OFF -DBUILD_TESTING=OFF \
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc-posix \
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++-posix \
  -DCMAKE_FIND_ROOT_PATH=/usr/x86_64-w64-mingw32 \
  -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY \
  -DCMAKE_CXX_FLAGS=-Wa,-mbig-obj \
  -DCMAKE_EXE_LINKER_FLAGS=-static
cmake --build build/mingw-vm --target nilinterpreter
wine build/mingw-vm/nilinterpreter.exe --version
```

The link should complete without import-library aliases or extra library
search paths. For a consumer check, bundle a VM project with the host
`nilbuild build --interpreter` option pointing to the resulting executable.
Run the bundle under Wine and check its output and exit status. This
cross-build check leaves native Windows SDK qualification separate.
