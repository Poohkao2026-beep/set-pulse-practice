#pragma once

#include "setpulse/event.hpp"

#include <array>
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

inline void put_u32_le(std::vector<std::uint8_t> &output, std::uint32_t value) {
  output.push_back(static_cast<std::uint8_t>(value));
  output.push_back(static_cast<std::uint8_t>(value >> 8U));
  output.push_back(static_cast<std::uint8_t>(value >> 16U));
  output.push_back(static_cast<std::uint8_t>(value >> 24U));
}

inline void put_u64_le(std::vector<std::uint8_t> &output, std::uint64_t value) {
  for (unsigned int shift = 0; shift < 64U; shift += 8U) {
    output.push_back(static_cast<std::uint8_t>(value >> shift));
  }
}

inline void put_i64_le(std::vector<std::uint8_t> &output, std::int64_t value) {
  put_u64_le(output, static_cast<std::uint64_t>(value));
}

inline std::vector<std::uint8_t> serialize_trade(const TradeEvent &trade) {
  std::vector<std::uint8_t> output;
  output.reserve(50);
  put_u64_le(output, trade.wall_clock_ns);
  put_u64_le(output, trade.monotonic_ns);
  put_u64_le(output, trade.source_sequence);
  put_u32_le(output, trade.instrument_id);
  put_i64_le(output, trade.price_ticks);
  put_u64_le(output, trade.quantity);
  return output;
}

inline std::vector<std::uint8_t> generate_synthetic_trades(std::uint64_t seed, std::size_t count) {
  SplitMix64 random(seed);
  std::vector<std::uint8_t> output;
  output.reserve(count * 44U);
  for (std::size_t i = 0; i < count; ++i) {
    TradeEvent trade{
        1700000000000000000ULL + i,
        i,
        i,
        100U + static_cast<std::uint32_t>(random.next() % 3U),
        100000LL + static_cast<std::int64_t>(random.next() % 1000U),
        1ULL + random.next() % 100ULL,
    };
    const auto bytes = serialize_trade(trade);
    output.insert(output.end(), bytes.begin(), bytes.end());
  }
  return output;
}

} // namespace setpulse
