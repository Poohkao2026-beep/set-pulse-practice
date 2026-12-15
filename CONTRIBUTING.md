# Contributing

Use C++20 and the existing warning flags. Keep event data synthetic, document format
changes, and do not claim unsupported protocol or durability behavior.

If a coding agent does the work, give it a prompt built from
[working with coding agents](docs/agent-contract.md): the invariants it must keep,
the files it may edit and the checks the result must pass.

## Build and tests

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
cmake --preset release
cmake --build --preset release
ctest --preset release
```

## Formatting and static analysis

Make sure LLVM's `bin` directory is on `PATH`.

```powershell
$cpp = git ls-files '*.cpp' '*.hpp'
clang-format --dry-run -Werror $cpp
$sources = git ls-files '*.cpp'
$include = (Get-Location).Path + '\include'
clang-tidy $sources -- -std=c++20 -I $include -Wall -Wextra -Wpedantic -Wconversion -Wshadow
```

## Sanitizers

```powershell
$env:PATH = "C:\Program Files\LLVM\bin;$env:PATH"
cmake --preset asan-ubsan
cmake --build --preset asan-ubsan
ctest --preset asan-ubsan
cmake --preset tsan
cmake --build --preset tsan
```

The ASan/UBSan preset is verified on the documented Windows LLVM toolchain. Windows
Clang currently rejects the TSan flag. On Linux, run ThreadSanitizer with GCC:

```sh
cmake --preset tsan-gcc
cmake --build --preset tsan-gcc
ctest --preset tsan-gcc
```
