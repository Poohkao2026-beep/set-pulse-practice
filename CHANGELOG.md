# Changelog

Notable changes to this project are recorded here.

## [Unreleased]

### Changed

- Moved trade encoding into `setpulse/codec.hpp`; the generator, journal, replay digest
  and ingest tool now share one implementation.
- The journal reader decodes fields as little-endian instead of copying host-order bytes.
- `MpmcRing::try_push` overloads delegate to `try_emplace` instead of repeating the loop.
- CI builds Debug and Release and runs ASan/UBSan and TSan on Linux.

### Fixed

- `setpulse-ingest` now reports a failed close instead of exiting with success.
- A torn final record is counted in full in `truncated_bytes`; the 8-byte record
  header was previously left out.

## [0.1.0] - 2026-12-01

### Added

- C++20 build, bounded MPMC ring and synthetic TradeEvent generation.
- Basic sequence classification, CRC32C journal scan/recovery and replay digest.
- Integer market state, ingest/replay/inspect programs and local benchmark code.

### Documentation

- Documented current format, limitations and verification status.
