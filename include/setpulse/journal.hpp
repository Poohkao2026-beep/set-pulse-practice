#pragma once

#include "setpulse/event.hpp"

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace setpulse {

std::uint32_t crc32c(const std::uint8_t *data, std::size_t size) noexcept;

class JournalWriter {
public:
  explicit JournalWriter(const std::string &path);
  bool append(const TradeEvent &trade);
  void sync();
  bool close();

private:
  std::ofstream stream_;
  std::uint64_t accepted_ = 0;
};

struct RecoveredJournal {
  std::vector<TradeEvent> trades;
  std::uint64_t corrupted_records = 0;
  std::uint64_t truncated_bytes = 0;
};

// Throws std::runtime_error if the file cannot be opened or read.
RecoveredJournal recover_journal(const std::string &path);

} // namespace setpulse
