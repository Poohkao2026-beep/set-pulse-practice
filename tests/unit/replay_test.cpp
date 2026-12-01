#include "setpulse/replay.hpp"
#include "setpulse/synthetic.hpp"

#include <iostream>

int run_replay_tests() {
  setpulse::RecoveredJournal first;
  setpulse::RecoveredJournal second;
  for (std::size_t i = 0; i < 100U; ++i) {
    setpulse::TradeEvent trade{1U, i, i, 7U, 100U, 5U};
    first.trades.push_back(trade);
    second.trades.push_back(trade);
  }
  if (setpulse::replay_digest(first) != setpulse::replay_digest(second)) {
    std::cerr << "[FAIL] replay digest mismatch\n";
    return 1;
  }
  std::cout << "[PASS] replay digest identical across runs (SYNTHETIC)\n";
  return 0;
}
