# MPMC microbenchmark

Five runs of the release `setpulse-mpmc-benchmark` executable were recorded on
2026-12-01. Each run performs 1,000,000 single-threaded push/pop pairs on a capacity-4096
ring. There is no warm-up. The executable reports one push followed by one pop as one
operation.

| Run | Elapsed time | Pairs per second |
|---:|---:|---:|
| 1 | 0.0181662 s | 55.04729 million |
| 2 | 0.0185816 s | 53.81668 million |
| 3 | 0.0185900 s | 53.79236 million |
| 4 | 0.0189361 s | 52.80918 million |
| 5 | 0.0194462 s | 51.42393 million |
| Median | 0.0185900 s | 53.79236 million |
| Observed throughput range | — | 51.42393–55.04729 million |
| CPU | Intel Core i9-14900HX, 24 cores / 32 threads, P/E hybrid, 36 MB L3 |
| Memory | 23.7 GiB |
| OS | Windows x64 |
| Compiler | GCC/G++ 16.2.0 |
| Build preset | `benchmark` / Release |

The benchmark was not pinned to performance cores and ran without a warm-up. It measures
only one thread and is not comparable to the proposed multi-threaded throughput target.
These results describe this run only.
