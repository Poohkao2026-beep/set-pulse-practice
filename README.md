# SET-PULSE Practice

[![SET-PULSE build](https://github.com/Poohkao2026-beep/set-pulse-practice/actions/workflows/build.yml/badge.svg)](https://github.com/Poohkao2026-beep/set-pulse-practice/actions/workflows/build.yml)

If you write a stream of events to disk and replay it twice, do you get exactly
the same result? And when the file is damaged, does the system tell you what it
lost instead of quietly carrying on? This C++20 project answers both questions
for a synthetic trade stream: it generates seeded events, journals them with
CRC32C framing, and replays the journal to a digest you can compare.

It is a standalone learning project. Every market event is synthetic: there are
no exchange feeds, brokers, orders or trading strategies, and no claim of SET
protocol compatibility. The planned SET-PULSE flagship is a separate design
that will not reuse this code.

## What it looks like

Same seed, same journal, same digest, every run:

```text
$ setpulse-ingest --seed 42 --count 1000 --output events.spl
SYNTHETIC setpulse-ingest: seed=42 records=1000 output=events.spl
$ setpulse-replay --input events.spl
SYNTHETIC setpulse-replay: records=1000 corrupted=0 truncated_bytes=0 digest=10628449459779512318
```

Cut 20 bytes off the end, as a crash mid-write would, and recovery keeps the
999 complete records and reports the 32-byte partial one:

```text
SYNTHETIC setpulse-replay: records=999 corrupted=0 truncated_bytes=32 digest=12888737220947669329
```

Flip one byte inside a record, and the checksum rejects that record alone:

```text
SYNTHETIC setpulse-inspect: records=999 corrupted=1 truncated_bytes=0
```

Damage changes the digest, so two replays agree only when they read the same
bytes.

## Status

| Area | Status | Notes |
|---|---|---|
| CMake build and unit tests | Working | Debug and Release pass in CI on Linux (GCC) and in a recorded local Windows run. |
| Bounded MPMC ring | Partial | Push/pop, shutdown flag and a 4-producer/4-consumer test, clean under TSan. |
| Synthetic events | Partial | Seeded Trade generation and canonical bytes; no feed adapter interface or historical reader. |
| Sequence integrity | Partial | Basic sequence, duplicate, gap and out-of-order classification. |
| Journal | Partial | Append, CRC32C scan, torn-tail and corrupt-record recovery, explicit little-endian decoding; no segment rotation or durable `fsync`. |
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

On Windows, use `.\build\release\setpulse-ingest.exe` and so on. Two replays
of the same journal print the same digest; seed 42 with 1,000 records gives
`10628449459779512318`, and inspect reports 1,000 records with nothing corrupt
or truncated.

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
