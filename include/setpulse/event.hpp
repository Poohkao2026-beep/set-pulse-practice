#pragma once

#include <cstdint>
#include <string_view>

namespace setpulse {

enum class EventKind : std::uint16_t {
  Trade = 1,
  QuoteUpdate = 2,
  InstrumentDefinition = 3,
  SessionStatus = 4,
  Heartbeat = 5,
  SequenceReset = 6,
  SnapshotBoundary = 7,
};

struct TradeEvent {
  std::uint64_t wall_clock_ns;
  std::uint64_t monotonic_ns;
  std::uint64_t source_sequence;
  std::uint32_t instrument_id;
  std::int64_t price_ticks;
  std::uint64_t quantity;
};

constexpr std::string_view synthetic_label() noexcept { return "SYNTHETIC"; }

} // namespace setpulse
