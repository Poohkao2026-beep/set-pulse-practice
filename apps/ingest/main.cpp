#include "setpulse/journal.hpp"
#include "setpulse/synthetic.hpp"

#include <cstdio>
#include <string>
#include <string_view>

int main(int argc, char **argv) {
  try {
    std::string output = "events.spl";
    std::uint64_t seed = 42U;
    std::size_t count = 10000U;
    for (int i = 1; i < argc; ++i) {
      const std::string_view arg(argv[i]);
      if (arg == "--seed" && i + 1 < argc)
        seed = std::stoull(argv[++i]);
      if (arg == "--count" && i + 1 < argc)
        count = std::stoull(argv[++i]);
      if (arg == "--output" && i + 1 < argc)
        output = argv[++i];
    }
    setpulse::JournalWriter writer(output);
    setpulse::SplitMix64 random(seed);
    for (std::size_t i = 0; i < count; ++i) {
      setpulse::TradeEvent trade{1700000000000000000ULL + i,
                                 i,
                                 i,
                                 100U + static_cast<std::uint32_t>(random.next() % 3U),
                                 100000LL + static_cast<std::int64_t>(random.next() % 1000U),
                                 1ULL + random.next() % 100ULL};
      if (!writer.append(trade))
        return 1;
    }
    writer.sync();
    writer.close();
    const int written = std::printf("SYNTHETIC setpulse-ingest: seed=%llu records=%zu output=%s\n",
                                    static_cast<unsigned long long>(seed), count, output.c_str());
    if (written < 0) {
      return 1;
    }
    return 0;
  } catch (const std::exception &error) {
    std::fprintf(stderr, "setpulse-ingest: %s\n", error.what());
    return 2;
  }
}
