#include "setpulse/core/mpmc_ring.hpp"
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <exception>

int main() {
  try {
    constexpr std::uint64_t count = 1000000U;
    setpulse::core::MpmcRing<std::uint64_t, 4096> ring;
    const auto start = std::chrono::steady_clock::now();
    for (std::uint64_t i = 0; i < count; ++i) {
      while (ring.try_push(i) == setpulse::core::RingPushStatus::Full) {
      }
      if (const std::optional<std::uint64_t> value = ring.try_pop(); !value) {
        return 1;
      }
    }
    const auto end = std::chrono::steady_clock::now();
    const std::chrono::duration<double> seconds = end - start;
    const int written =
        std::printf("SYNTHETIC benchmark: operations=%llu seconds=%.7g events_per_second=%.7g\n",
                    static_cast<unsigned long long>(count), seconds.count(),
                    static_cast<double>(count) / seconds.count());
    return written < 0 ? 1 : 0;
  } catch (const std::exception &error) {
    std::fprintf(stderr, "setpulse-mpmc-benchmark: %s\n", error.what());
    return 2;
  }
}
