#include "setpulse/market.hpp"

#include <iostream>

int run_market_tests() {
  setpulse::MarketState state;
  state.apply(setpulse::TradeEvent{1U, 1U, 1U, 7U, 100U, 2U});
  state.apply(setpulse::TradeEvent{2U, 2U, 2U, 7U, 200U, 1U});
  if (state.volume != 3U || state.trade_count != 2U) {
    std::cerr << "[FAIL] market volume\n";
    return 1;
  }
  if (state.vwap() != 133U) {
    std::cerr << "[FAIL] market VWAP\n";
    return 1;
  }
  if (state.last_price_ticks != 200U) {
    std::cerr << "[FAIL] market last price\n";
    return 1;
  }
  std::cout << "[PASS] integer VWAP and market volume reference (SYNTHETIC)\n";
  return 0;
}
