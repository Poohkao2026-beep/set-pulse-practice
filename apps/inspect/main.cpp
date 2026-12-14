#include "setpulse/journal.hpp"

#include <cstdio>
#include <string>
#include <string_view>

int main(int argc, char **argv) {
  try {
    std::string input = "events.spl";
    for (int i = 1; i < argc; ++i) {
      const std::string_view arg(argv[i]);
      if (arg == "--input" && i + 1 < argc)
        input = argv[++i];
    }
    const setpulse::RecoveredJournal journal = setpulse::recover_journal(input);
    const int written = std::printf("SYNTHETIC setpulse-inspect: records=%zu corrupted=%llu "
                                    "truncated_bytes=%llu\n",
                                    journal.trades.size(),
                                    static_cast<unsigned long long>(journal.corrupted_records),
                                    static_cast<unsigned long long>(journal.truncated_bytes));
    if (written < 0) {
      return 1;
    }
    // A record that failed its CRC32C check is lost data, so scripts and CI
    // must be able to see it without parsing the line. A torn tail
    // (truncated_bytes) is the expected result of a crash mid-append and
    // still exits 0.
    return journal.corrupted_records > 0 ? 3 : 0;
  } catch (const std::exception &error) {
    std::fprintf(stderr, "setpulse-inspect: %s\n", error.what());
    return 2;
  }
}
