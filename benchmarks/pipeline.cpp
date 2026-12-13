// Multi-threaded ring throughput and journal append/replay throughput.
//
// Every run is validated: the ring runs check that the consumed count and the
// sum of all values match what the producers sent, and the journal runs check
// that recovery returns every record with no corruption and that two replays
// of the same journal produce the same digest. A failed check exits non-zero,
// so a printed number always comes from a run that delivered correct data.
//
// Output is CSV on stdout: one row per measured repetition, followed by a
// summary row (median, min, max) per case.

#include "setpulse/core/mpmc_ring.hpp"
#include "setpulse/journal.hpp"
#include "setpulse/replay.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
constexpr std::size_t kCapacity = 4096;

struct Summary {
  double median;
  double min;
  double max;
};

Summary summarize(std::vector<double> values) {
  std::sort(values.begin(), values.end());
  const std::size_t n = values.size();
  const double median =
      (n % 2U == 1U) ? values[n / 2U] : (values[n / 2U - 1U] + values[n / 2U]) / 2.0;
  return {median, values.front(), values.back()};
}

// Returns items per second; exits on a validation failure.
double run_ring(unsigned producers, unsigned consumers, std::uint64_t items_per_producer) {
  setpulse::core::MpmcRing<std::uint64_t, kCapacity> ring;
  std::atomic<bool> go{false};
  std::atomic<std::uint64_t> consumed{0};
  std::atomic<std::uint64_t> sum{0};
  const std::uint64_t total = items_per_producer * producers;

  std::vector<std::thread> threads;
  threads.reserve(producers + consumers);
  for (unsigned p = 0; p < producers; ++p) {
    threads.emplace_back([&, p] {
      while (!go.load(std::memory_order_acquire)) {
      }
      const std::uint64_t base = static_cast<std::uint64_t>(p) * items_per_producer;
      for (std::uint64_t i = 0; i < items_per_producer; ++i) {
        while (ring.try_push(base + i + 1U) != setpulse::core::RingPushStatus::Pushed) {
        }
      }
    });
  }
  for (unsigned c = 0; c < consumers; ++c) {
    threads.emplace_back([&] {
      while (!go.load(std::memory_order_acquire)) {
      }
      std::uint64_t local_sum = 0;
      std::uint64_t local_count = 0;
      while (consumed.load(std::memory_order_relaxed) < total) {
        if (const auto value = ring.try_pop()) {
          local_sum += *value;
          ++local_count;
          consumed.fetch_add(1U, std::memory_order_relaxed);
        }
      }
      sum.fetch_add(local_sum, std::memory_order_relaxed);
      (void)local_count;
    });
  }

  const auto start = Clock::now();
  go.store(true, std::memory_order_release);
  for (auto &thread : threads) {
    thread.join();
  }
  const auto end = Clock::now();

  // Values are 1..total, so the expected sum is total * (total + 1) / 2.
  const std::uint64_t expected_sum = total * (total + 1U) / 2U;
  if (consumed.load() != total || sum.load() != expected_sum) {
    std::fprintf(stderr, "ring validation failed: consumed=%llu sum=%llu expected_sum=%llu\n",
                 static_cast<unsigned long long>(consumed.load()),
                 static_cast<unsigned long long>(sum.load()),
                 static_cast<unsigned long long>(expected_sum));
    std::exit(3);
  }
  const std::chrono::duration<double> seconds = end - start;
  return static_cast<double>(total) / seconds.count();
}

struct JournalRun {
  double append_per_second;
  double recover_replay_per_second;
};

JournalRun run_journal(const std::filesystem::path &path, std::uint64_t count,
                       std::uint64_t &digest_out) {
  std::filesystem::remove(path);
  std::vector<setpulse::TradeEvent> trades;
  trades.reserve(count);
  for (std::uint64_t i = 0; i < count; ++i) {
    trades.push_back({1700000000000000000ULL + i, i, i, 100U + static_cast<std::uint32_t>(i % 3U),
                      100000LL + static_cast<std::int64_t>(i % 1000U), 1ULL + i % 100ULL});
  }

  const auto append_start = Clock::now();
  {
    setpulse::JournalWriter writer(path.string());
    for (const auto &trade : trades) {
      if (!writer.append(trade)) {
        std::fprintf(stderr, "journal append failed\n");
        std::exit(4);
      }
    }
    if (!writer.close()) {
      std::fprintf(stderr, "journal close failed\n");
      std::exit(4);
    }
  }
  const auto append_end = Clock::now();

  const auto replay_start = Clock::now();
  const setpulse::RecoveredJournal journal = setpulse::recover_journal(path.string());
  const std::uint64_t digest = setpulse::replay_digest(journal);
  const auto replay_end = Clock::now();

  if (journal.trades.size() != count || journal.corrupted_records != 0U ||
      journal.truncated_bytes != 0U) {
    std::fprintf(stderr, "journal validation failed: records=%zu corrupt=%llu truncated=%llu\n",
                 journal.trades.size(), static_cast<unsigned long long>(journal.corrupted_records),
                 static_cast<unsigned long long>(journal.truncated_bytes));
    std::exit(5);
  }
  digest_out = digest;

  const std::chrono::duration<double> append_seconds = append_end - append_start;
  const std::chrono::duration<double> replay_seconds = replay_end - replay_start;
  return {static_cast<double>(count) / append_seconds.count(),
          static_cast<double>(count) / replay_seconds.count()};
}

void print_summary(const char *name, const std::vector<double> &values) {
  const Summary s = summarize(values);
  std::printf("summary,%s,median=%.6g,min=%.6g,max=%.6g,repetitions=%zu\n", name, s.median, s.min,
              s.max, values.size());
}

} // namespace

int main(int argc, char **argv) {
  try {
    int repetitions = 15;
    if (argc > 1) {
      repetitions = std::max(1, std::atoi(argv[1]));
    }
    constexpr std::uint64_t ring_items = 2'000'000U;
    constexpr std::uint64_t journal_items = 1'000'000U;
    const unsigned hw = std::max(2U, std::thread::hardware_concurrency());

    std::printf("SYNTHETIC benchmark, hardware_concurrency=%u, repetitions=%d\n", hw, repetitions);
    std::printf("kind,case,repetition,value_per_second\n");

    struct RingCase {
      const char *name;
      unsigned producers;
      unsigned consumers;
    };
    std::vector<RingCase> cases{{"ring_1p1c", 1, 1}};
    if (hw >= 4U) {
      cases.push_back({"ring_2p2c", 2, 2});
    }

    for (const auto &c : cases) {
      run_ring(c.producers, c.consumers, ring_items / c.producers); // warm-up, not recorded
      std::vector<double> values;
      for (int r = 0; r < repetitions; ++r) {
        const double v = run_ring(c.producers, c.consumers, ring_items / c.producers);
        values.push_back(v);
        std::printf("ring,%s,%d,%.6g\n", c.name, r, v);
      }
      print_summary(c.name, values);
    }

    const auto path = std::filesystem::temp_directory_path() / "setpulse-pipeline-bench.spl";
    std::uint64_t first_digest = 0;
    std::vector<double> append_values;
    std::vector<double> replay_values;
    for (int r = -1; r < repetitions; ++r) {
      std::uint64_t digest = 0;
      const JournalRun run = run_journal(path, journal_items, digest);
      if (r < 0) {
        first_digest = digest; // warm-up also fixes the expected digest
        continue;
      }
      if (digest != first_digest) {
        std::fprintf(stderr, "replay digest changed between runs\n");
        return 6;
      }
      append_values.push_back(run.append_per_second);
      replay_values.push_back(run.recover_replay_per_second);
      std::printf("journal,append,%d,%.6g\n", r, run.append_per_second);
      std::printf("journal,recover_replay,%d,%.6g\n", r, run.recover_replay_per_second);
    }
    std::filesystem::remove(path);
    print_summary("journal_append", append_values);
    print_summary("journal_recover_replay", replay_values);
    std::printf("replay_digest=%016llx (identical across all repetitions)\n",
                static_cast<unsigned long long>(first_digest));
    return 0;
  } catch (const std::exception &error) {
    std::fprintf(stderr, "setpulse-pipeline-benchmark: %s\n", error.what());
    return 2;
  }
}
