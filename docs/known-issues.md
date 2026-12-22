# Known issues

## ThreadSanitizer

The installed LLVM 23.1.6 Windows compiler targets `x86_64-pc-windows-msvc` and rejects
`-fsanitize=thread`, so TSan cannot run on the Windows machine. On Linux, the new
`tsan-gcc` preset (GCC 13.3) builds and runs the full test suite, including the
4-producer/4-consumer ring test, and the multi-threaded pipeline benchmark with no
ThreadSanitizer reports (13 December 2026). CI runs the same preset on every push.

## Records that can be lost without a warning

Found on 22 December 2026. Not fixed yet.

- **Full disk.** `setpulse-ingest` can print `records=200` and exit 0 when only 157 records
  reached the disk.
- **Missing or reordered records.** Replay doesn't check that sequence numbers are continuous.
  Removing 100 whole records, or swapping two, gives `corrupted=0` and exit 0. The digest
  changes, but that helps only if the right digest is already known.
- **A cut exactly between two records.** The file looks complete, because the format stores no
  record count.
- **Bad numbers.** `--count 12junk` is read as 12, and `--count -1` keeps writing until
  something stops it.

## Recovery and state limits

The journal reader checks every header field and counts a mismatch as one corrupted
record, and it steps over a frame with a damaged size field because every frame is 52 bytes
(see the `chaos` check in [verification.md](verification.md)). It still decodes the
layout this build writes whatever the header says, so it cannot read another version, and
it uses native `memcpy` when decoding fields, which assumes a little-endian host. `ofstream::flush()` is not a durable-write operation. Market-state accumulators
can overflow, and sequence state is not partitioned by feed/session.

## Incomplete components

Historical and versioned fixture readers, richer synthetic fault modes, recovery
boundaries, timed/step replay, quote state, metrics, and fuzz targets are not implemented.
`setpulse-mpmc-benchmark` is single-threaded, unpinned and has no warm-up.
`setpulse-pipeline-benchmark` adds multi-threaded ring runs and journal append/replay runs
with a warm-up and validation, but it is still unpinned. Neither result is a throughput
guarantee.
