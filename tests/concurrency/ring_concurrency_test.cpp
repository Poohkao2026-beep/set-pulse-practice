#include "setpulse/core/mpmc_ring.hpp"

#include <atomic>
#include <cstdint>
#include <iostream>
#include <thread>

int run_ring_concurrency_tests() {
  constexpr std::uint64_t per_producer = 10000;
  setpulse::core::MpmcRing<std::uint64_t, 1024> ring;
  std::atomic<std::uint64_t> received{0};
  std::atomic<bool> producers_done{false};

  std::thread consumers[4];
  for (std::thread &consumer : consumers) {
    consumer = std::thread([&ring, &received, &producers_done]() {
      while (!producers_done.load(std::memory_order_acquire)) {
        if (const auto value = ring.try_pop(); value) {
          received.fetch_add(*value, std::memory_order_relaxed);
        }
      }
      while (const auto value = ring.try_pop()) {
        received.fetch_add(*value, std::memory_order_relaxed);
      }
    });
  }

  std::thread producers[4];
  for (std::size_t producer = 0; producer < 4; ++producer) {
    producers[producer] = std::thread([&ring, producer]() {
      for (std::uint64_t i = 0; i < per_producer; ++i) {
        const std::uint64_t value = producer * per_producer + i;
        while (ring.try_push(value) == setpulse::core::RingPushStatus::Full) {
        }
      }
    });
  }
  for (std::thread &producer : producers) {
    producer.join();
  }
  producers_done.store(true, std::memory_order_release);
  for (std::thread &consumer : consumers) {
    consumer.join();
  }

  const std::uint64_t expected = (4 * per_producer * (4 * per_producer - 1)) / 2;
  if (received.load(std::memory_order_relaxed) != expected) {
    std::cerr << "[FAIL] ring concurrency sum mismatch\n";
    return 1;
  }
  std::cout << "[PASS] MPMC ring 4 producers/4 consumers (SYNTHETIC)\n";
  return 0;
}
