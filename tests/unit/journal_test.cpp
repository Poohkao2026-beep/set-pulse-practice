#include "setpulse/journal.hpp"
#include "setpulse/synthetic.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <vector>

int run_journal_tests() {
  const auto open_mode = [](std::ios::openmode left, std::ios::openmode right) {
    return std::bit_or<std::ios::openmode>{}(left, right);
  };
  const std::filesystem::path path =
      std::filesystem::temp_directory_path() / "setpulse-journal-test.spl";
  setpulse::JournalWriter writer(path.string());
  setpulse::TradeEvent trade{1U, 2U, 42U, 7U, 100U, 5U};
  if (!writer.append(trade)) {
    std::cerr << "[FAIL] journal append\n";
    return 1;
  }
  writer.sync();
  if (!writer.close())
    return 1;
  setpulse::RecoveredJournal recovered = setpulse::recover_journal(path.string());
  if (recovered.trades.size() != 1U || recovered.trades[0].source_sequence != 42U)
    return 1;
  std::ofstream truncate(path, open_mode(std::ios::binary, std::ios::trunc));
  truncate.write("SP", 2);
  truncate.close();
  recovered = setpulse::recover_journal(path.string());
  if (recovered.truncated_bytes != 2U)
    return 1;
  setpulse::JournalWriter corrupt_writer(path.string());
  if (!corrupt_writer.append(setpulse::TradeEvent{3U, 4U, 43U, 7U, 100U, 5U}))
    return 1;
  corrupt_writer.close();
  std::fstream corruption(path,
                          open_mode(open_mode(std::ios::binary, std::ios::in), std::ios::out));
  corruption.seekp(24U, std::ios::beg);
  char byte = 0;
  corruption.read(&byte, 1);
  byte = static_cast<char>(static_cast<unsigned char>(byte) ^ 0xffU);
  corruption.seekp(24U, std::ios::beg);
  corruption.write(&byte, 1);
  corruption.close();
  recovered = setpulse::recover_journal(path.string());
  if (recovered.corrupted_records < 1U) {
    std::cerr << "[FAIL] journal corruption detection\n";
    return 1;
  }
  // The writer's frame holds exactly the bytes serialize_trade gives, so the
  // golden journal hash cannot move with the writer.
  const setpulse::TradeEvent first{11U, 12U, 13U, 14U, -15, 16U};
  const setpulse::TradeEvent second{21U, 22U, 23U, 24U, 25, 26U};
  {
    setpulse::JournalWriter pair_writer(path.string());
    if (!pair_writer.append(first) || !pair_writer.append(second) || !pair_writer.close())
      return 1;
  }
  std::ifstream written(path, std::ios::binary);
  std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(written),
                                  std::istreambuf_iterator<char>()};
  written.close();
  const std::vector<std::uint8_t> encoded = setpulse::serialize_trade(first);
  if (bytes.size() != 16U + 2U * 52U ||
      !std::equal(encoded.begin(), encoded.end(), bytes.begin() + 24)) {
    std::cerr << "[FAIL] journal frame encoding\n";
    return 1;
  }
  // A flipped bit in the first frame's size field costs that record only.
  bytes[16] = static_cast<std::uint8_t>(bytes[16] ^ 0x10U);
  {
    std::ofstream damaged(path, open_mode(std::ios::binary, std::ios::trunc));
    damaged.write(reinterpret_cast<const char *>(bytes.data()),
                  static_cast<std::streamsize>(bytes.size()));
  }
  recovered = setpulse::recover_journal(path.string());
  if (recovered.corrupted_records != 1U || recovered.truncated_bytes != 0U ||
      recovered.trades.size() != 1U || recovered.trades[0].source_sequence != 23U) {
    std::cerr << "[FAIL] journal resynchronises after a damaged size field\n";
    return 1;
  }
  std::filesystem::remove(path);
  // A path that does not exist is an error, not an empty journal.
  bool threw = false;
  try {
    static_cast<void>(setpulse::recover_journal(path.string()));
  } catch (const std::runtime_error &) {
    threw = true;
  }
  if (!threw) {
    std::cerr << "[FAIL] recovering a missing journal must throw\n";
    return 1;
  }
  std::cout << "[PASS] journal append recovery and truncation (SYNTHETIC)\n";
  return 0;
}
