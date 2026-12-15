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
| CPU | Intel Core i9-14900HX, 24 cores / 32 threads, hybrid |
| Memory | 23.7 GiB |
| OS | Windows x64 |
| Compiler | GCC/G++ 16.2.0 |
| Build preset | `benchmark` / Release |

The benchmark was not pinned to performance cores and ran without a warm-up. It measures
only one thread and is not comparable to the proposed multi-threaded throughput target.
These results describe this run only.

# Linux run with the multi-threaded pipeline benchmark

Recorded on 2026-12-13 on a 4-vCPU Intel Xeon @ 2.30 GHz cloud VM (KVM guest, Linux 6.18,
GCC 13.3.0, `release` preset). Raw output is in
[`benchmarks/results/linux-x86_64-2026-12-13`](../../benchmarks/results/linux-x86_64-2026-12-13/).
Threads were not pinned.

| Setup | Value |
|---|---|
| Compiler and flags | GCC 13.3.0, `release` preset (CMake `Release`): `-O3 -DNDEBUG`. No `-march=native`, no LTO, no profile-guided optimisation. |
| Ring | `setpulse::core::MpmcRing<std::uint64_t, 4096>`: 8-byte items, 4096 slots |
| Ring workload | 2,000,000 items in total, split evenly across producers. Producers and consumers busy-spin on full and empty; no sleep or yield. |
| Contention cases | 1 producer / 1 consumer, and 2 producers / 2 consumers. More threads than the 4 vCPUs was not measured, because it would time the scheduler, not the ring. |
| Journal workload | 1,000,000 trades in 52-byte CRC32C frames, written to a file in the system temp folder. There is no `fsync`, so the append number is the page cache's speed, not the disk's. |
| Single-thread case | `setpulse-mpmc-benchmark`: 1,000,000 push/pop pairs on the same `MpmcRing<std::uint64_t, 4096>`, no warm-up |

Each consumer also adds 1 to a shared counter for every item it takes, so it knows when to
stop. That counter is a second contended cache line, so part of the 2/2 slowdown comes from
the benchmark itself, not only from the ring.

`setpulse-pipeline-benchmark 15` runs one unrecorded warm-up and then 15 measured
repetitions of each case. Every repetition is validated: ring runs check the delivered count
and the sum of all values, and journal runs check that recovery returns every record with no
corruption or truncation and that every replay produces the same digest
(`830bd5cfd90b69be`). A failed check exits non-zero, so no number comes from a bad run.

| Case | What it measures | Median | Min–max |
|---|---|---:|---:|
| Single thread, push then pop | `setpulse-mpmc-benchmark`, 11 runs | 89.78 million pairs/s | 87.54–90.11 million |
| Ring, 1 producer / 1 consumer | 2,000,000 items across threads | 7.51 million items/s | 6.47–7.74 million |
| Ring, 2 producers / 2 consumers | 2,000,000 items, contended | 2.68 million items/s | 2.17–3.47 million |
| Journal append | 1,000,000 trades written with CRC32C framing | 2.27 million records/s | 2.24–2.33 million |
| Journal recover + replay | Read, verify, rebuild and digest 1,000,000 trades | 2.07 million records/s | 2.03–2.09 million |

The single-thread number never contends, so it is an upper bound on per-operation cost, not
a cross-thread throughput figure. Crossing threads costs about 12× on this VM because every
handoff moves a cache line between cores, and adding a second producer and consumer cuts
throughput to about a third because they contend on the same two counters. The journal runs are about 40× slower than the
single-thread ring per item; I have not profiled them yet, so they are the clearest next target.

The same build passed the full test suite and one pipeline-benchmark run under
ThreadSanitizer (`tsan-gcc` preset) with no reports.
