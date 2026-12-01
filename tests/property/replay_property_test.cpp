#include "setpulse/replay.hpp"
#include "setpulse/synthetic.hpp"

#include <iostream>

int run_replay_property_tests() {
  setpulse::RecoveredJournal journal;
  setpulse::SplitMix64 random(0xdecafbadULL);
  for (std::size_t i = 0; i < 10000U; ++i) {
    setpulse::TradeEvent trade{random.next(),
                               i,
                               i,
                               static_cast<std::uint32_t>(random.next() % 1000U),
                               static_cast<std::int64_t>(random.next()),
                               random.next()};
    journal.trades.push_back(trade);
  }
  const std::uint64_t digest = setpulse::replay_digest(journal);
  if (digest == 0U) {
    std::cerr << "[FAIL] replay digest zero for synthetic property input\n";
    return 1;
  }
  std::cout << "[PASS] replay property 10000 synthetic trades (SYNTHETIC)\n";
  return 0;
}
