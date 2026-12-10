#pragma once

// Canonical little-endian encoding shared by the generator, journal and replay.
// See docs/protocols/event-schema.md for the byte layout.

#include "setpulse/event.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace setpulse {

inline constexpr std::size_t trade_payload_size = 44U;
using TradePayload = std::array<std::uint8_t, trade_payload_size>;

template <typename UInt> constexpr void store_le(std::uint8_t *out, UInt value) noexcept {
  for (std::size_t i = 0; i < sizeof(UInt); ++i) {
    out[i] = static_cast<std::uint8_t>(value >> (8U * i));
  }
}

template <typename UInt> constexpr UInt load_le(const std::uint8_t *data) noexcept {
  UInt value = 0;
  for (std::size_t i = 0; i < sizeof(UInt); ++i) {
    value |= static_cast<UInt>(static_cast<UInt>(data[i]) << (8U * i));
  }
  return value;
}

template <typename UInt> void append_le(std::vector<std::uint8_t> &output, UInt value) {
  std::array<std::uint8_t, sizeof(UInt)> bytes{};
  store_le(bytes.data(), value);
  output.insert(output.end(), bytes.begin(), bytes.end());
}

constexpr TradePayload encode_trade(const TradeEvent &trade) noexcept {
  TradePayload out{};
  store_le(out.data(), trade.wall_clock_ns);
  store_le(out.data() + 8U, trade.monotonic_ns);
  store_le(out.data() + 16U, trade.source_sequence);
  store_le(out.data() + 24U, trade.instrument_id);
  store_le(out.data() + 28U, static_cast<std::uint64_t>(trade.price_ticks));
  store_le(out.data() + 36U, trade.quantity);
  return out;
}

// `data` must point to at least trade_payload_size bytes.
constexpr TradeEvent decode_trade(const std::uint8_t *data) noexcept {
  return TradeEvent{
      load_le<std::uint64_t>(data),
      load_le<std::uint64_t>(data + 8U),
      load_le<std::uint64_t>(data + 16U),
      load_le<std::uint32_t>(data + 24U),
      static_cast<std::int64_t>(load_le<std::uint64_t>(data + 28U)),
      load_le<std::uint64_t>(data + 36U),
  };
}

} // namespace setpulse
