#include "setpulse/journal.hpp"

#include "setpulse/synthetic.hpp"

#include <array>
#include <cstring>
#include <functional>

namespace setpulse {

std::uint32_t crc32c(const std::uint8_t *data, std::size_t size) noexcept {
  std::uint32_t crc = 0xffffffffU;
  for (std::size_t i = 0; i < size; ++i) {
    crc ^= data[i];
    for (unsigned int bit = 0; bit < 8U; ++bit) {
      crc = (crc >> 1U) ^ (0x82f63b78U & (0U - (crc & 1U)));
    }
  }
  return crc ^ 0xffffffffU;
}

namespace {
constexpr std::uint32_t magic = 0x504d5453U;
constexpr std::uint32_t record_size = 44U;

std::ios::openmode combine_open_modes(std::ios::openmode left, std::ios::openmode right) {
  return std::bit_or<std::ios::openmode>{}(left, right);
}

void put_u32(std::ofstream &stream, std::uint32_t value) {
  std::array<std::uint8_t, 4> bytes{
      static_cast<std::uint8_t>(value), static_cast<std::uint8_t>(value >> 8U),
      static_cast<std::uint8_t>(value >> 16U), static_cast<std::uint8_t>(value >> 24U)};
  stream.write(reinterpret_cast<const char *>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
}
} // namespace

JournalWriter::JournalWriter(const std::string &path)
    : stream_(path, combine_open_modes(std::ios::binary, std::ios::trunc)) {
  put_u32(stream_, magic);
  put_u32(stream_, 1U);
  put_u32(stream_, record_size);
  put_u32(stream_, 0U);
  stream_.flush();
}

bool JournalWriter::append(const TradeEvent &trade) {
  if (!stream_) {
    return false;
  }
  const std::vector<std::uint8_t> bytes = serialize_trade(trade);
  put_u32(stream_, static_cast<std::uint32_t>(bytes.size()));
  put_u32(stream_, crc32c(bytes.data(), bytes.size()));
  stream_.write(reinterpret_cast<const char *>(bytes.data()),
                static_cast<std::streamsize>(bytes.size()));
  ++accepted_;
  return stream_.good();
}

void JournalWriter::sync() { stream_.flush(); }

bool JournalWriter::close() {
  stream_.close();
  return !stream_.fail();
}

RecoveredJournal recover_journal(const std::string &path) {
  RecoveredJournal result;
  std::ifstream stream(path, std::ios::binary);
  if (!stream) {
    return result;
  }
  stream.seekg(0, std::ios::end);
  const std::streamoff length = stream.tellg();
  stream.seekg(0, std::ios::beg);
  if (length < 16) {
    result.truncated_bytes = static_cast<std::uint64_t>(length);
    return result;
  }
  std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
  stream.read(reinterpret_cast<char *>(bytes.data()), length);
  if (bytes.size() < 16U) {
    return result;
  }
  const std::uint32_t stored_magic =
      static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8U) |
      (static_cast<std::uint32_t>(bytes[2]) << 16U) | (static_cast<std::uint32_t>(bytes[3]) << 24U);
  if (stored_magic != magic) {
    ++result.corrupted_records;
  }
  std::size_t offset = 16U;
  while (offset < bytes.size()) {
    if (bytes.size() - offset < 8U) {
      result.truncated_bytes += bytes.size() - offset;
      break;
    }
    std::uint32_t size = static_cast<std::uint32_t>(bytes[offset]) |
                         (static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U) |
                         (static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U) |
                         (static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U);
    std::uint32_t checksum = static_cast<std::uint32_t>(bytes[offset + 4U]) |
                             (static_cast<std::uint32_t>(bytes[offset + 5U]) << 8U) |
                             (static_cast<std::uint32_t>(bytes[offset + 6U]) << 16U) |
                             (static_cast<std::uint32_t>(bytes[offset + 7U]) << 24U);
    offset += 8U;
    if (size != record_size || bytes.size() - offset < size) {
      result.truncated_bytes += bytes.size() - offset;
      break;
    }
    if (crc32c(bytes.data() + offset, size) != checksum) {
      ++result.corrupted_records;
      offset += size;
      continue;
    }
    TradeEvent trade{};
    std::memcpy(&trade.wall_clock_ns, bytes.data() + offset, 8U);
    std::memcpy(&trade.monotonic_ns, bytes.data() + offset + 8U, 8U);
    std::memcpy(&trade.source_sequence, bytes.data() + offset + 16U, 8U);
    std::memcpy(&trade.instrument_id, bytes.data() + offset + 24U, 4U);
    std::memcpy(&trade.price_ticks, bytes.data() + offset + 28U, 8U);
    std::memcpy(&trade.quantity, bytes.data() + offset + 36U, 8U);
    result.trades.push_back(trade);
    offset += size;
  }
  return result;
}

} // namespace setpulse
