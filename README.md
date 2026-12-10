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
| Bounded MPMC ring | Partial | Push/pop, shutdown flag and a 4-producer/4-consumer test; no successful TSan run yet. |
| Synthetic events | Partial | Seeded Trade generation and canonical bytes; no feed adapter interface or historical reader. |
| Sequence integrity | Partial | Basic sequence, duplicate, gap and out-of-order classification. |
| Journal | Partial | Append, CRC32C scan and recovery with explicit little-endian decoding; no segment rotation or durable `fsync`. |
| Replay | Partial | Ordered journal scan and deterministic digest; timing and range modes are absent. |
| Market state | Partial | Last trade, volume, count and integer VWAP; overflow and quote state need work. |
| Metrics and fuzzing | Not verified | No implementation or fuzz target is present. |
| Sanitizers | Working on Linux | ASan/UBSan and TSan pass with GCC 13 on Linux and run in CI. TSan is unavailable on the Windows Clang target. |
| GitHub Actions | Linux | Debug, Release, ASan/UBSan and TSan jobs on Ubuntu with GCC; Windows is not built in CI. |

## Build and test

Use CMake 3.28 or newer, Ninja, and a C++20-capable GCC.

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug

cmake --preset release
cmake --build --preset release
ctest --preset release
```

## Run

Run these commands from the repository root after building the release preset:

```sh
./build/release/setpulse-ingest --seed 42 --count 1000 --output events.spl
./build/release/setpulse-replay --input events.spl
./build/release/setpulse-inspect --input events.spl
```

On Windows, use `.\build\release\setpulse-ingest.exe` and so on. Replay reports a digest. With the same journal, two
runs should agree (seed 42 with 1,000 records gives `10628449459779512318`); inspect should report 1,000 records and no corrupt or truncated
bytes for this demo.

The programs identify output as synthetic. The current CLI supports only these basic
arguments; unsupported options such as replay speed and verification switches are not
implemented.

## Repository layout

- `include/setpulse/`, `src/`: public types, the shared byte codec and core processing
- `apps/`: synthetic ingest, replay and inspection tools
- `tests/`: unit, property and concurrency tests
- `benchmarks/`: standalone MPMC microbenchmark
- `docs/`: architecture, schemas, toolchain notes and measured results

## Documentation

Start with [Foundation notes](docs/foundation-notes.md): what I tested, what I learned, and which questions are still open.

- [Architecture overview](docs/architecture/overview.md)
- [Concurrency contract](docs/architecture/concurrency.md)
- [Event schema](docs/protocols/event-schema.md)
- [Journal format](docs/protocols/journal-format.md)
- [Replay determinism](docs/architecture/replay-determinism.md)
- [Failure model](docs/architecture/failure-model.md)
- [Benchmark results](docs/performance/benchmarks.md)
- [Known issues](docs/known-issues.md)
- [Changelog](CHANGELOG.md)
- [Contributing](CONTRIBUTING.md)

## Tooling

Parts of the scaffolding, repetitive CI and build automation, and test generation were done with GitHub Copilot. Design decisions, review and verification are by the author.
