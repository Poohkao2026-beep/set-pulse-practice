#include "setpulse/market.hpp"

#include <limits>

namespace setpulse {

void MarketState::apply(const TradeEvent &trade) noexcept {
  last_price_ticks = trade.price_ticks;
  trade_count += 1;
  if (volume <= std::numeric_limits<std::uint64_t>::max() - trade.quantity) {
    volume += trade.quantity;
  } else {
    volume = std::numeric_limits<std::uint64_t>::max();
  }
  if (trade.price_ticks >= 0) {
    const std::uint64_t price = static_cast<std::uint64_t>(trade.price_ticks);
    if (trade.quantity != 0 &&
        price <= std::numeric_limits<std::uint64_t>::max() / trade.quantity) {
      vwap_numerator += price * trade.quantity;
    }
  }
  vwap_denominator += trade.quantity;
}

std::uint64_t MarketState::vwap() const noexcept {
  if (vwap_denominator == 0) {
    return 0;
  }
  return vwap_numerator / vwap_denominator;
}

} // namespace setpulse
