# Performance Environment

Recorded on 2026-12-01. These values describe the actual test machine.

- CPU: Intel Core i9-14900HX
- Cores/threads: 24 cores / 32 threads
- Hybrid topology: Intel P/E-core hybrid
- L3 cache: 36 MB
- RAM: 23.7 GiB
- OS: Microsoft Windows, x64
- Compiler: GCC/G++ 16.2.0 for local baseline
- Governor: not yet benchmarked
- GPU: Intel UHD Graphics and NVIDIA GeForce RTX 5070 Laptop GPU
- GPU code: explicitly out of scope

## Linux run, 2026-12-13

- CPU: Intel Xeon @ 2.30 GHz, 4 vCPUs, KVM guest on a shared cloud host
- RAM: 15 GiB
- OS: Linux 6.18, Ubuntu 24.04 userland
- Compiler: GCC 13.3.0 (`release` and `tsan-gcc` presets)
- Pinning and governor: not controlled
