# Known issues

## ThreadSanitizer

The installed LLVM 23.1.6 Windows compiler targets `x86_64-pc-windows-msvc` and rejects
`-fsanitize=thread`, so TSan cannot run on the Windows machine. On Linux, the new
`tsan-gcc` preset (GCC 13.3) builds and runs the full test suite, including the
4-producer/4-consumer ring test, and the multi-threaded pipeline benchmark with no
ThreadSanitizer reports (13 December 2026). CI runs the same preset on every push.

## Recovery and state limits

The journal reader does not validate header version or header payload-size fields, does
not resynchronize after malformed record lengths, and uses native `memcpy` when decoding
fields. `ofstream::flush()` is not a durable-write operation. Market-state accumulators
can overflow, and sequence state is not partitioned by feed/session.

## Incomplete components

Historical and versioned fixture readers, richer synthetic fault modes, recovery
boundaries, timed/step replay, quote state, metrics, and fuzz targets are not implemented.
`setpulse-mpmc-benchmark` is single-threaded, unpinned and has no warm-up.
`setpulse-pipeline-benchmark` adds multi-threaded ring runs and journal append/replay runs
with a warm-up and validation, but it is still unpinned. Neither result is a throughput
guarantee.
