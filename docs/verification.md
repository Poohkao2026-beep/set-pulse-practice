# Verification

One command checks every claim in the README that a machine can check.

```sh
python3 tools/verify.py doctor            # can this machine run the checks?
python3 tools/verify.py run --all         # release, asan-ubsan, tsan, replay, corruption, lint
python3 tools/verify.py run replay --json # one check, machine-readable
```

It needs Python 3.9+, CMake 3.28+ and a C++20 compiler; `lint` also needs clang-format and clang-tidy. CI runs the same script, one check per job, with GCC and Clang.

## What each check proves

| Check | Proves | Does not prove |
| --- | --- | --- |
| `release` | Release build with warnings as errors; every unit, property and concurrency test | Absence of races or memory errors |
| `asan-ubsan` | No out-of-bounds access, use-after-free, leak or undefined behaviour on tested paths | Paths the tests never run |
| `tsan` | No data race in the 4×4 ring test or a one-run pipeline benchmark | Every interleaving |
| `replay` | Seed 42 × 100,000 trades gives a journal with a pinned SHA-256, and replay gives the pinned digest twice | Determinism on big-endian or non-x86 targets |
| `corruption` | One flipped bit is caught by CRC32C: replay and inspect exit 3 and lose exactly one record. A torn tail exits 0 and keeps every complete record | Recovery after a damaged length field |
| `lint` | clang-format clean; clang-tidy `bugprone-*` and `clang-analyzer-*` clean with warnings as errors | Other check families |

`python3 tools/verify.py list` prints this from the code, so it cannot drift from what runs.

## The golden run

`replay` pins two values:

| Value | |
| --- | --- |
| Journal SHA-256 for `--seed 42 --count 100000` | `e9d0dcf689e1948ebd7489125d12cf288c6df515d056820d62a63f4793be3aa1` |
| Replay digest | `7387416633502481878` |

GCC 13.3 and Clang 18.1 on x86-64 Linux produce the same journal byte for byte and the same digest. Pinning the journal hash as well as the digest separates two failures: if the hash moves, the encoding or the generator changed; if only the digest moves, replay changed.

An intentional format change updates both values here and in `tools/verify.py` in the same commit, with the reason in the commit message.

## Exit status of replay and inspect

| Code | Meaning |
| --- | --- |
| 0 | Every record passed its CRC32C check. A torn tail is reported in `truncated_bytes` and still exits 0, because an interrupted append is expected after a crash |
| 1 | The summary line could not be written |
| 2 | An error, such as a missing file |
| 3 | At least one corrupted record was skipped |

Before this change, a corrupted journal exited 0 and a script could only notice by parsing the output. The `corruption` check fails against that older behaviour.

## Troubleshooting

- **`vm.mmap_rnd_bits is 32`**: run `sudo sysctl vm.mmap_rnd_bits=28` before `tsan`. `doctor` checks this.
- **Clang cannot link `-fsanitize=...`**: install the sanitizer runtime matching your Clang, for example `libclang-rt-18-dev` on Ubuntu, or use `--cxx g++`. `doctor` checks this too.
- **Windows**: `tsan` needs Linux, and the script has only been run on Linux so far. Use the CMake presets in the README on Windows.
