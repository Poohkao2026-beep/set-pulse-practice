# Known issues

## ThreadSanitizer on Windows

The LLVM 23.1.6 Windows compiler targets `x86_64-pc-windows-msvc` and rejects
`-fsanitize=thread`. TSan is verified on Linux with GCC instead, locally and in CI.

## Recovery and state limits

The journal reader does not validate header version or header payload-size fields, does
not resynchronize after malformed record lengths. `ofstream::flush()` is not a durable-write operation. Market-state accumulators
can overflow, and sequence state is not partitioned by feed/session.

## Incomplete components

Historical and versioned fixture readers, richer synthetic fault modes, recovery
boundaries, timed/step replay, quote state, metrics, and fuzz targets are not implemented.
The benchmark is single-threaded, unpinned and has no warm-up; its numbers are a local
microbenchmark result, not a throughput guarantee.

## Next steps

Sequence gap recovery, segment-based journal rotation, out-of-process recovery fixtures,
original-timing replay and metrics.
