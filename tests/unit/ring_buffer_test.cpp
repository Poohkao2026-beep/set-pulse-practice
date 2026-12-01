#include "setpulse/core/mpmc_ring.hpp"

#include <iostream>
#include <optional>

namespace {
int failures = 0;

void check(bool condition, const char *message) {
  if (!condition) {
    std::cerr << "[FAIL] " << message << '\n';
    ++failures;
  }
}
} // namespace

int run_ring_buffer_tests() {
  setpulse::core::MpmcRing<int, 4> ring;
  check(ring.empty(), "ring starts empty");
  check(ring.try_push(10) == setpulse::core::RingPushStatus::Pushed, "push 10");
  check(ring.try_emplace(20) == setpulse::core::RingPushStatus::Pushed, "emplace 20");
  check(ring.size() == 2, "size after pushes");
  const std::optional<int> first = ring.try_pop();
  const std::optional<int> second = ring.try_pop();
  check(first == 10, "pop FIFO 10");
  check(second == 20, "pop FIFO 20");
  check(ring.try_pop() == std::nullopt, "pop empty");

  for (int i = 0; i < 4; ++i) {
    check(ring.try_push(i) == setpulse::core::RingPushStatus::Pushed, "fill ring");
  }
  check(ring.full(), "ring reports full");
  check(ring.try_push(99) == setpulse::core::RingPushStatus::Full, "full push rejected");
  ring.shutdown();
  check(ring.try_push(100) == setpulse::core::RingPushStatus::ShutDown, "shutdown rejects push");
  check(failures == 0, "ring test failures");
  return failures;
}
