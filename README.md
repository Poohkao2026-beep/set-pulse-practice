<p align="center"><img src=".github/brand/banner.png" alt="SET-PULSE Practice: journal, sequence checks and deterministic replay in C++20" width="100%"></p>

# SET-PULSE Practice

This is a standalone C++20 learning project. I started with a simple question:
if I write a stream of events to disk and replay it twice, do I get the same
result both times? The flagship SET-PULSE is separate and will not use this
repository or its code.

The project is an offline C++20 exercise in ingestion, sequence checks, journaling,
and replay. Every market event is synthetic. There are no exchange feeds, brokers,
orders, or trading strategies here, and no claim of SET protocol compatibility.

## Status

| Area | Status | Notes |
|---|---|---|
| CMake build and unit tests | Working | The recorded Windows run and a fresh direct GCC 14.2 Linux build both passed the Debug and Release tests. [GitHub's initial Linux CMake Debug run passed](https://github.com/Poohkao2026-beep/set-pulse-practice/actions/runs/46632093899). |
| Bounded MPMC ring | Working | Push/pop, shutdown flag and a 4-producer/4-consumer test, clean under ThreadSanitizer on Linux (GCC 13.3). |
| Synthetic events | Partial | Seeded Trade generation and canonical bytes; no feed adapter interface or historical reader. |
| Sequence integrity | Partial | Basic sequence, duplicate, gap and out-of-order classification. |
| Journal | Partial | Append, CRC32C scan and recovery; no segment rotation or durable `fsync`. |
| Replay | Partial | Ordered journal scan and deterministic digest; timing and range modes are absent. |
| Market state | Partial | Last trade, volume, count and integer VWAP; overflow and quote state need work. |
| Metrics and fuzzing | Not verified | No implementation or fuzz target is present. |
| Sanitizers | Working on Linux | ASan/UBSan and TSan run in CI with GCC and Clang. Windows Clang cannot run TSan. |
| GitHub Actions | Linux, GCC and Clang | `tools/verify.py` per check: Release, ASan/UBSan, TSan, golden replay, corruption detection, clang-format and clang-tidy. This workflow does not run Windows. |

## Measured performance

One run on 13 December 2026. Every repetition checks its own output before it is counted, and
a failed check stops the run. These are throughput numbers from a shared cloud VM, so read them
as one data point, not a promise. Full method, raw output and caveats are in
[Benchmark results](docs/performance/benchmarks.md).

| Setup | Value |
|---|---|
| Machine | Intel Xeon @ 2.30 GHz, 4 vCPUs, KVM guest on a shared cloud host, Linux 6.18 |
| Compiler and flags | GCC 13.3.0, `release` preset: `-O3 -DNDEBUG`, no `-march`, no LTO |
| Ring payload | `std::uint64_t` (8 bytes), ring capacity 4096 |
| Threads | Not pinned; producers and consumers busy-spin on full and empty |
| Repetitions | 1 warm-up, then 15 measured; median and min–max reported |
| Journal | 1,000,000 trades, 52-byte frames, written to the system temp folder with no `fsync` |

| Case | Median |
|---|---:|
| Ring, single thread push + pop | 89.8 million pairs/s |
| Ring, 1 producer to 1 consumer | 7.5 million items/s |
| Ring, 2 producers to 2 consumers | 2.7 million items/s |
| Journal append, CRC32C framed | 2.3 million records/s |
| Journal recover + deterministic replay | 2.1 million records/s |

Replaying the same 1,000,000-trade journal 16 times gave the same digest every time.

## Build and test

Use CMake 3.28 or newer, Ninja, and a C++20-capable GCC. Run these commands
from a dedicated checkout of this repository, not your home directory.

```powershell
cmake --preset debug
cmake --build --preset debug
ctest --preset debug

cmake --preset release
cmake --build --preset release
ctest --preset release
```

To run every check CI runs, in one command (Linux). On macOS,
`asan-ubsan` fails because it turns on leak detection, which Apple's compiler doesn't support.

```sh
python3 tools/verify.py run --all
```

It also replays a pinned 100,000-trade journal and requires the same digest
as the golden run, and flips one bit in a journal to prove CRC32C catches it.
[Verification](docs/verification.md) says what each check proves and what it
does not.

## Run

Run these commands from the repository root after building the release preset:

```powershell
.\build\release\setpulse-ingest.exe --seed 42 --count 1000 --output events.spl
.\build\release\setpulse-replay.exe --input events.spl
.\build\release\setpulse-inspect.exe --input events.spl
```

On Linux, run the same commands using paths such as `./build/release/setpulse-ingest`
and omit the `.exe` suffix. Replay reports a digest. With the same journal, two
runs should agree; inspect should report 1,000 records and no corrupt or truncated
bytes for this demo.

Exit status: 0 when every record passed its CRC32C check, 3 when replay or
inspect skipped at least one corrupted record, 2 on an error such as a missing
file, and 1 if the summary line could not be written. A truncated tail from an
interrupted append is reported in `truncated_bytes` and still exits 0.

Exit 0 doesn't yet prove that nothing is missing. See
[records that can be lost without a warning](docs/known-issues.md#records-that-can-be-lost-without-a-warning).

The programs identify output as synthetic. The current CLI supports only these basic
arguments; unsupported options such as replay speed and verification switches are not
implemented.

## Repository layout

- `include/setpulse/`, `src/`: public types and core processing
- `apps/`: synthetic ingest, replay and inspection tools
- `tests/`: unit, property and concurrency tests
- `benchmarks/`: single-thread ring microbenchmark and the validated multi-threaded pipeline benchmark
- `docs/`: architecture, schemas, operations, decisions and measured results

## Documentation

Start with [Foundation notes](docs/foundation-notes.md): what I tested, what I learned, and which questions are still open.

- [Architecture overview](docs/architecture/overview.md)
- [Concurrency contract](docs/architecture/concurrency.md)
- [Event schema](docs/protocols/event-schema.md)
- [Journal format](docs/protocols/journal-format.md)
- [Replay determinism](docs/architecture/replay-determinism.md)
- [Failure model](docs/architecture/failure-model.md)
- [Benchmark results](docs/performance/benchmarks.md)
- [Verification](docs/verification.md)
- [Working with coding agents](docs/agent-contract.md)
- [Known issues](docs/known-issues.md)
- [Development notes](docs/development-notes.md)
- [Contributing](CONTRIBUTING.md)

## Tooling

This project was built with AI tools. Parts of the scaffolding, repetitive CI and build automation, and test generation were done with GitHub Copilot. Claude wrote much of the verification tooling, the multi-threaded benchmark, and later changes to the journal reader and writer, including the missing-file fix. The commit history records which commits credit Claude.
