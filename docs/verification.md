# Verification

One command checks every claim in the README that a machine can check.

```sh
python3 tools/verify.py doctor            # can this machine run the checks?
python3 tools/verify.py run --all         # release, asan-ubsan, tsan, replay, corruption, chaos, fixtures, lint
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
| `corruption` | One flipped bit is caught by CRC32C: replay and inspect exit 3 and lose exactly one record. A torn tail exits 0 and keeps every complete record | Damage outside a record's payload (`chaos` covers the size field and header), or whole records that are missing or out of order |
| `chaos` | 50 seeded runs damage a clean 2,000-record journal six ways: truncation, a torn write, and one bit flipped in a record, its CRC, its size field and the file header. A damaged record exits 3 and costs only that record; a cut or torn tail exits 0, keeps every complete record and counts every dropped byte; the digest is that of the surviving records; two replays print the same line. On Linux and macOS it also kills a live ingest of 2,000,000 records 50 times with SIGKILL and checks the file is a byte-identical prefix of a clean one | Damage that keeps a valid CRC32C, damage in two places at once, or durability: the writer flushes but does not fsync |
| `fixtures` | Eight fixed journals in `tests/fixtures/journal`, each damaged one known way (a torn tail; one bit flipped in a payload, a CRC, a size field and the header; a cut header) plus a missing file, give replay's pinned exit code, counts and digest | Damage the eight files do not show; `chaos` varies where damage lands |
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
| 0 | Every record passed its checks. A torn tail (fewer than 52 bytes after the last whole frame) is reported in `truncated_bytes` and still exits 0, because an interrupted append is expected after a crash |
| 1 | The summary line could not be written |
| 2 | An error, such as a missing file |
| 3 | At least one corrupted record was skipped, or the file header was damaged |

Before this change, a corrupted journal exited 0 and a script could only notice by parsing the output. The `corruption` check fails against that older behaviour.

## The chaos check

`chaos` is the adversarial half of `corruption`. Its expected results come from the file layout alone (a 16-byte header, then 52-byte frames), not from what the reader happens to do, and the digest it expects is recomputed in Python from the surviving records. The first run, before the reader was fixed, found four faults:

- A flipped bit in a frame's size field made replay stop and call the rest of the file a torn tail, exiting 0 with up to every later record lost.
- A flipped bit in the header's version, record-size or reserved field went unnoticed.
- A cut or torn tail was under-counted by 8 bytes whenever the frame header survived.
- The same under-count showed after a SIGKILL during ingest.

The reader now steps over fixed 52-byte frames, checks every header field and counts the whole torn tail. The writer builds each frame on the stack and writes it once, with the same bytes as before, so the golden journal hash and digest did not move. In a GCC 13 `-O3` build, `JournalWriter::append` used to call `operator new` (19 call sites after inlining) and `ostream::write` three times per record; it now makes one call, to `ostream::write` (`objdump -dr` on `journal.cpp.o`).

## The fixture check

`chaos` draws new damage from a seed each run, which finds faults but makes a single failure hard to look at. `fixtures` is the opposite: eight small journals committed byte for byte, each with one fault you can open in a hex editor, and the answer replay must give for it.

```sh
python3 tools/journal_fixtures.py check build/release/setpulse-replay   # run them
python3 tools/journal_fixtures.py make  build/release/setpulse-ingest   # rebuild them
```

`make` writes an 8-trade journal with seed 42, damages copies at fixed offsets and writes `expected.json`. The counts and digests in it come from the Python model in `tools/verify.py`, never from replay, so a reader bug cannot write its own answer key. `check` also compares each file's SHA-256, so a fixture changed without new answers fails. `tools/test_verify.py` checks, without any build, that each bit-flip file differs from the clean one in exactly one bit, that the cut files are prefixes, and that the clean digest is the model's.

The first run found one fault: replay of a path that does not exist printed `records=0` and exited 0, the same as an empty but valid journal, so a mistyped path in a script looked like success. `recover_journal` now throws when it cannot open the file, and replay and inspect exit 2.

## Troubleshooting

- **`vm.mmap_rnd_bits is 32`**: run `sudo sysctl vm.mmap_rnd_bits=28` before `tsan`. `doctor` checks this.
- **Clang cannot link `-fsanitize=...`**: install the sanitizer runtime matching your Clang, for example `libclang-rt-18-dev` on Ubuntu, or use `--cxx g++`. `doctor` checks this too.
- **Windows**: `tsan` needs Linux, and the script has only been run on Linux so far. Use the CMake presets in the README on Windows.
