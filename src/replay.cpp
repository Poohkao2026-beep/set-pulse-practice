#include "setpulse/replay.hpp"

#include "setpulse/codec.hpp"

namespace setpulse {

namespace {
constexpr std::uint64_t fnv_offset_basis = 14695981039346656037ULL;
constexpr std::uint64_t fnv_prime = 1099511628211ULL;
} // namespace

std::uint64_t replay_digest(const RecoveredJournal &journal) noexcept {
  std::uint64_t hash = fnv_offset_basis;
  for (const TradeEvent &trade : journal.trades) {
    for (const std::uint8_t byte : encode_trade(trade)) {
      hash ^= byte;
      hash *= fnv_prime;
    }
  }
  hash ^= journal.corrupted_records;
  hash *= fnv_prime;
  hash ^= journal.truncated_bytes;
  hash *= fnv_prime;
  return hash;
}

} // namespace setpulse
