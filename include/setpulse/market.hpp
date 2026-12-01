#pragma once

#include "setpulse/event.hpp"

#include <cstdint>

namespace setpulse {

struct MarketState {
  std::int64_t last_price_ticks = 0;
  std::uint64_t volume = 0;
  std::uint64_t trade_count = 0;
  std::uint64_t vwap_numerator = 0;
  std::uint64_t vwap_denominator = 0;

  void apply(const TradeEvent &trade) noexcept;
  std::uint64_t vwap() const noexcept;
};

} // namespace setpulse
