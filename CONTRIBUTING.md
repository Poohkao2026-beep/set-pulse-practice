# Contributing

Use C++20 and the existing warning flags. Keep event data synthetic, document format
changes, and do not claim unsupported protocol or durability behavior.

## Build and tests

```sh
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
cmake --preset release && cmake --build --preset release && ctest --preset release
```

## Formatting and static analysis

```sh
clang-format --dry-run -Werror $(git ls-files '*.cpp' '*.hpp')
clang-tidy $(git ls-files '*.cpp') -- -std=c++20 -Iinclude -Wall -Wextra -Wpedantic -Wconversion -Wshadow
```

On Windows, put LLVM's `bin` directory on `PATH` and run the same commands from
PowerShell, replacing `$(...)` with a variable such as `$cpp = git ls-files '*.cpp'`.

## Sanitizers

Linux, GCC or Clang:

```sh
cmake -S . -B build/asan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DSETPULSE_SANITIZERS=ON
cmake --build build/asan && ctest --test-dir build/asan

cmake -S . -B build/tsan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DSETPULSE_TSAN=ON
cmake --build build/tsan && ctest --test-dir build/tsan
```

If TSan aborts with `unexpected memory mapping`, lower ASLR entropy with
`sudo sysctl vm.mmap_rnd_bits=28`.

The `asan-ubsan` preset is also verified on the Windows LLVM toolchain. Windows Clang
rejects `-fsanitize=thread`.
