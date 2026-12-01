#include "setpulse/replay.hpp"

namespace setpulse {

namespace {
void hash_little_endian(std::uint64_t &hash, std::uint64_t value,
                        unsigned int byte_count) noexcept {
  for (unsigned int index = 0; index < byte_count; ++index) {
    const unsigned int shift = index * 8U;
    hash ^= static_cast<std::uint8_t>(value >> shift);
    hash *= 1099511628211ULL;
  }
}
} // namespace

std::uint64_t replay_digest(const RecoveredJournal &journal) noexcept {
  std::uint64_t hash = 14695981039346656037ULL;
  for (const TradeEvent &trade : journal.trades) {
    hash_little_endian(hash, trade.wall_clock_ns, 8U);
    hash_little_endian(hash, trade.monotonic_ns, 8U);
    hash_little_endian(hash, trade.source_sequence, 8U);
    hash_little_endian(hash, trade.instrument_id, 4U);
    hash_little_endian(hash, static_cast<std::uint64_t>(trade.price_ticks), 8U);
    hash_little_endian(hash, trade.quantity, 8U);
  }
  hash ^= journal.corrupted_records;
  hash *= 1099511628211ULL;
  hash ^= journal.truncated_bytes;
  hash *= 1099511628211ULL;
  return hash;
}

} // namespace setpulse
