#include "setpulse/event.hpp"

#include <cstdint>
#include <iostream>

namespace {
int failures = 0;

void check(bool condition, const char *message) {
  if (!condition) {
    std::cerr << "[FAIL] " << message << '\n';
    ++failures;
  }
}
} // namespace

int run_event_tests() {
  setpulse::TradeEvent trade{
      1000000ULL, 900000ULL, 42ULL, 7U, 123450LL, 100ULL,
  };
  check(trade.source_sequence == 42U, "trade sequence is explicit");
  check(trade.wall_clock_ns != trade.monotonic_ns, "wall and monotonic clocks remain separate");
  check(setpulse::synthetic_label() == "SYNTHETIC", "synthetic label is explicit");
  check(static_cast<std::uint16_t>(setpulse::EventKind::Trade) == 1U,
        "event kind is version-stable");
  return failures;
}
