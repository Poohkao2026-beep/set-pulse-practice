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
      if (!writer.append(setpulse::next_synthetic_trade(random, i)))
        return 1;
    }
    writer.sync();
    if (!writer.close()) {
      std::fprintf(stderr, "setpulse-ingest: failed to write %s\n", output.c_str());
      return 1;
    }
    std::printf("SYNTHETIC setpulse-ingest: seed=%llu records=%zu output=%s\n",
                static_cast<unsigned long long>(seed), count, output.c_str());
    return 0;
  } catch (const std::exception &error) {
    std::fprintf(stderr, "setpulse-ingest: %s\n", error.what());
    return 2;
  }
}
