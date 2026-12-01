# Development notes

- Added a C++20 CMake build, a bounded MPMC ring, a fixed-width trade event, and a seeded
  synthetic generator with canonical little-endian encoding.
- Added basic sequence classification, CRC32C journal writing and scanning, a replay
  digest, integer market state, and three small command-line programs.
- Debug and release builds and test suites pass with GCC 16.2.0 on Windows. The
  ASan/UBSan test suite passes with LLVM 23.1.6. Windows Clang does not support TSan for
  its MSVC target.
- The standalone benchmark preset ran five times. See
  [benchmark results](performance/benchmarks.md) for the setup and measurements.
