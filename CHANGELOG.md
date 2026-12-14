# Changelog

Notable changes to this project are recorded here.

## [Unreleased]

### Added

- `tools/verify.py`: one command for Release, ASan/UBSan, TSan, a golden replay
  run, corruption detection and lint, with a JSON report. CI runs it with GCC and Clang.

### Changed

- `setpulse-replay` and `setpulse-inspect` exit 3 when they skip a corrupted
  record. They used to exit 0, so a script could not see lost data.

## [0.1.0] - 2026-12-01

### Added

- C++20 build, bounded MPMC ring and synthetic TradeEvent generation.
- Basic sequence classification, CRC32C journal scan/recovery and replay digest.
- Integer market state, ingest/replay/inspect programs and local benchmark code.

### Documentation

- Documented current format, limitations and verification status.
