#include "setpulse/journal.hpp"

#include <array>
#include <cstring>
#include <functional>
#include <stdexcept>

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
constexpr std::uint32_t version = 1U;
constexpr std::uint32_t record_size = 44U;
constexpr std::size_t header_bytes = 16U;
// Every frame is the same size: u32 record size, u32 CRC32C of the record,
// then the record. A reader can therefore find the next frame without
// trusting the size field, which the CRC does not cover.
constexpr std::size_t frame_bytes = 8U + record_size;

void store_u32(std::uint8_t *out, std::uint32_t value) noexcept {
  for (unsigned int index = 0; index < 4U; ++index) {
    out[index] = static_cast<std::uint8_t>(value >> (index * 8U));
  }
}

void store_u64(std::uint8_t *out, std::uint64_t value) noexcept {
  for (unsigned int index = 0; index < 8U; ++index) {
    out[index] = static_cast<std::uint8_t>(value >> (index * 8U));
  }
}

std::uint32_t load_u32(const std::uint8_t *in) noexcept {
  return static_cast<std::uint32_t>(in[0]) | (static_cast<std::uint32_t>(in[1]) << 8U) |
         (static_cast<std::uint32_t>(in[2]) << 16U) | (static_cast<std::uint32_t>(in[3]) << 24U);
}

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
  put_u32(stream_, version);
  put_u32(stream_, record_size);
  put_u32(stream_, 0U);
  stream_.flush();
}

bool JournalWriter::append(const TradeEvent &trade) {
  if (!stream_) {
    return false;
  }
  // The same bytes serialize_trade produces, built on the stack: an append
  // allocates nothing and reaches the stream in one write.
  std::array<std::uint8_t, frame_bytes> frame{};
  std::uint8_t *record = frame.data() + 8U;
  store_u64(record, trade.wall_clock_ns);
  store_u64(record + 8U, trade.monotonic_ns);
  store_u64(record + 16U, trade.source_sequence);
  store_u32(record + 24U, trade.instrument_id);
  store_u64(record + 28U, static_cast<std::uint64_t>(trade.price_ticks));
  store_u64(record + 36U, trade.quantity);
  store_u32(frame.data(), record_size);
  store_u32(frame.data() + 4U, crc32c(record, record_size));
  stream_.write(reinterpret_cast<const char *>(frame.data()),
                static_cast<std::streamsize>(frame.size()));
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
    // A missing or unreadable file is not an empty journal: say so, so a
    // mistyped path cannot pass for a journal with no trades in it.
    throw std::runtime_error("cannot open journal: " + path);
  }
  stream.seekg(0, std::ios::end);
  const std::streamoff length = stream.tellg();
  stream.seekg(0, std::ios::beg);
  if (length < static_cast<std::streamoff>(header_bytes)) {
    result.truncated_bytes = static_cast<std::uint64_t>(length);
    return result;
  }
  std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
  stream.read(reinterpret_cast<char *>(bytes.data()), length);
  if (static_cast<std::streamoff>(stream.gcount()) != length) {
    throw std::runtime_error("cannot read journal: " + path);
  }
  // A damaged header counts as one corrupted record. Frames are still read
  // with the layout this build writes, so a flipped header bit loses nothing.
  if (load_u32(bytes.data()) != magic || load_u32(bytes.data() + 4U) != version ||
      load_u32(bytes.data() + 8U) != record_size || load_u32(bytes.data() + 12U) != 0U) {
    ++result.corrupted_records;
  }
  std::size_t offset = header_bytes;
  while (offset < bytes.size()) {
    const std::size_t remaining = bytes.size() - offset;
    if (remaining < frame_bytes) {
      // An append cut short by a crash: every byte after the last whole frame.
      result.truncated_bytes += remaining;
      break;
    }
    const std::uint8_t *frame = bytes.data() + offset;
    const std::uint8_t *record = frame + 8U;
    offset += frame_bytes;
    if (load_u32(frame) != record_size || crc32c(record, record_size) != load_u32(frame + 4U)) {
      ++result.corrupted_records;
      continue;
    }
    TradeEvent trade{};
    std::memcpy(&trade.wall_clock_ns, record, 8U);
    std::memcpy(&trade.monotonic_ns, record + 8U, 8U);
    std::memcpy(&trade.source_sequence, record + 16U, 8U);
    std::memcpy(&trade.instrument_id, record + 24U, 4U);
    std::memcpy(&trade.price_ticks, record + 28U, 8U);
    std::memcpy(&trade.quantity, record + 36U, 8U);
    result.trades.push_back(trade);
  }
  return result;
}

} // namespace setpulse
