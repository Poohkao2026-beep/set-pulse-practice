#include "setpulse/journal.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>

int run_journal_tests() {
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
  std::ofstream truncate(path, std::ios::binary | std::ios::trunc);
  truncate.write("SP", 2);
  truncate.close();
  recovered = setpulse::recover_journal(path.string());
  if (recovered.truncated_bytes != 2U)
    return 1;

  // A torn final record: two whole records, then 20 bytes cut from the end.
  {
    setpulse::JournalWriter torn_writer(path.string());
    if (!torn_writer.append(trade) || !torn_writer.append(trade) || !torn_writer.close())
      return 1;
  }
  std::filesystem::resize_file(path, std::filesystem::file_size(path) - 20U);
  recovered = setpulse::recover_journal(path.string());
  // Each record is an 8-byte header plus a 44-byte payload; 52 - 20 = 32 bytes remain.
  if (recovered.trades.size() != 1U || recovered.truncated_bytes != 32U) {
    std::cerr << "[FAIL] torn record: trades=" << recovered.trades.size()
              << " truncated_bytes=" << recovered.truncated_bytes << "\n";
    return 1;
  }
  setpulse::JournalWriter corrupt_writer(path.string());
  if (!corrupt_writer.append(setpulse::TradeEvent{3U, 4U, 43U, 7U, 100U, 5U}))
    return 1;
  corrupt_writer.close();
  std::fstream corruption(path, std::ios::binary | std::ios::in | std::ios::out);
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
  std::filesystem::remove(path);
  std::cout << "[PASS] journal append recovery and truncation (SYNTHETIC)\n";
  return 0;
}
