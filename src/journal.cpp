#include "setpulse/journal.hpp"

#include "setpulse/codec.hpp"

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
constexpr std::uint32_t format_version = 1U;
constexpr std::size_t header_size = 16U;
constexpr std::size_t record_header_size = 8U;

void write_bytes(std::ofstream &stream, const std::vector<std::uint8_t> &bytes) {
  stream.write(reinterpret_cast<const char *>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
}
} // namespace

JournalWriter::JournalWriter(const std::string &path)
    : stream_(path, std::ios::binary | std::ios::trunc) {
  std::vector<std::uint8_t> header;
  append_le(header, magic);
  append_le(header, format_version);
  append_le(header, static_cast<std::uint32_t>(trade_payload_size));
  append_le(header, std::uint32_t{0});
  write_bytes(stream_, header);
  stream_.flush();
}

bool JournalWriter::append(const TradeEvent &trade) {
  if (!stream_) {
    return false;
  }
  const TradePayload payload = encode_trade(trade);
  std::vector<std::uint8_t> record;
  record.reserve(record_header_size + payload.size());
  append_le(record, static_cast<std::uint32_t>(payload.size()));
  append_le(record, crc32c(payload.data(), payload.size()));
  record.insert(record.end(), payload.begin(), payload.end());
  write_bytes(stream_, record);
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
  std::ifstream stream(path, std::ios::binary | std::ios::ate);
  if (!stream) {
    return result;
  }
  const std::streamoff length = stream.tellg();
  if (length < static_cast<std::streamoff>(header_size)) {
    result.truncated_bytes = static_cast<std::uint64_t>(length);
    return result;
  }
  std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
  stream.seekg(0, std::ios::beg);
  stream.read(reinterpret_cast<char *>(bytes.data()), length);

  if (load_le<std::uint32_t>(bytes.data()) != magic) {
    ++result.corrupted_records;
  }
  std::size_t offset = header_size;
  while (offset < bytes.size()) {
    if (bytes.size() - offset < record_header_size) {
      result.truncated_bytes += bytes.size() - offset;
      break;
    }
    const auto size = load_le<std::uint32_t>(bytes.data() + offset);
    const auto checksum = load_le<std::uint32_t>(bytes.data() + offset + 4U);
    if (size != trade_payload_size || bytes.size() - offset - record_header_size < size) {
      // Count the partial record's header too: everything from here on is unusable.
      result.truncated_bytes += bytes.size() - offset;
      break;
    }
    offset += record_header_size;
    const std::uint8_t *payload = bytes.data() + offset;
    offset += size;
    if (crc32c(payload, size) != checksum) {
      ++result.corrupted_records;
      continue;
    }
    result.trades.push_back(decode_trade(payload));
  }
  return result;
}

} // namespace setpulse
