# SET-PULSE Practice

@AGENTS.md

## Commands (Linux or WSL)
```
python3 tools/verify.py doctor
python3 tools/verify.py run --all     # release, asan-ubsan, tsan, replay, corruption, lint
```
Read `build/verify/report.json`: `"ok": true` is required. `lint` needs clang-format and clang-tidy.
On Windows use the CMake presets in the README; the verify script has been run on Linux only.

## Honesty
- Events are synthetic. Results here are practice measurements, not production or exchange performance.
