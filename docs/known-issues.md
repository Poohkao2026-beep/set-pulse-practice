# Known issues

## P1 and P7 environment records

The earlier blocker note did not identify P1 or P7 and stated that there were no open
blockers. The tracked repository contains no descriptions of those items, attempted
workarounds or missing prerequisites, so their status cannot be reported without
inventing details.

## ThreadSanitizer

The installed LLVM 23.1.6 Windows compiler targets `x86_64-pc-windows-msvc` and rejects
`-fsanitize=thread` during dependency scanning. Adding LLVM's resource compiler allowed
the preset to configure, but did not make TSan available. A supported Linux Clang runtime
is still needed to verify the MPMC queue under TSan.

## Recovery and state limits

The journal reader does not validate header version or header payload-size fields, does
not resynchronize after malformed record lengths, and uses native `memcpy` when decoding
fields. `ofstream::flush()` is not a durable-write operation. Market-state accumulators
can overflow, and sequence state is not partitioned by feed/session.

## Incomplete components

Historical and versioned fixture readers, richer synthetic fault modes, recovery
boundaries, timed/step replay, quote state, metrics, and fuzz targets are not implemented.
The benchmark is single-threaded, unpinned and has no warm-up; its numbers are a local
microbenchmark result, not a throughput guarantee.
