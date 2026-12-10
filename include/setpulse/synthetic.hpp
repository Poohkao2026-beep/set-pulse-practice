#pragma once

#include "setpulse/codec.hpp"
#include "setpulse/event.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace setpulse {

class SplitMix64 {
public:
  explicit SplitMix64(std::uint64_t seed) noexcept : state_(seed) {}

  std::uint64_t next() noexcept {
    state_ += 0x9e3779b97f4a7c15ULL;
    std::uint64_t value = state_;
    value = (value ^ (value >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27U)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31U);
  }

private:
  std::uint64_t state_;
};

// Produces the trade at position `index` of a seeded stream. Call it with
// consecutive indices on the same generator to reproduce the stream.
inline TradeEvent next_synthetic_trade(SplitMix64 &random, std::uint64_t index) noexcept {
  TradeEvent trade{};
  trade.wall_clock_ns = 1700000000000000000ULL + index;
  trade.monotonic_ns = index;
  trade.source_sequence = index;
  trade.instrument_id = 100U + static_cast<std::uint32_t>(random.next() % 3U);
  trade.price_ticks = 100000LL + static_cast<std::int64_t>(random.next() % 1000U);
  trade.quantity = 1ULL + random.next() % 100ULL;
  return trade;
}

inline std::vector<std::uint8_t> generate_synthetic_trades(std::uint64_t seed, std::size_t count) {
  SplitMix64 random(seed);
  std::vector<std::uint8_t> output;
  output.reserve(count * trade_payload_size);
  for (std::size_t i = 0; i < count; ++i) {
    const TradePayload payload = encode_trade(next_synthetic_trade(random, i));
    output.insert(output.end(), payload.begin(), payload.end());
  }
  return output;
}

} // namespace setpulse
