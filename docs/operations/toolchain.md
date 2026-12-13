# Toolchain used for verification

Recorded on 2026-12-01.

| Tool | Version |
|---|---|
| Windows | x64 |
| Git | 2.56.0.windows.2 |
| CMake | 4.4.4 |
| Ninja | 1.13.2 |
| GCC/G++ | 16.2.0 |
| LLVM/Clang, clang-format, clang-tidy | 23.1.6 |
| GDB | MSYS2 GDB |
| LLDB | LLVM 23.1.6 |
| Python | 3.15.2 |

Debug and release presets use GCC. ASan/UBSan uses LLVM Clang. The `tsan` preset uses
Clang; the installed Windows Clang target rejects TSan, so Linux uses the `tsan-gcc` preset.
