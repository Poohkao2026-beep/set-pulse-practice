#include <cstdio>
#include <exception>
#include <iostream>

int run_ring_buffer_tests();
int run_event_tests();
int run_codec_tests();
int run_ring_concurrency_tests();
int run_synthetic_tests();
int run_sequence_tests();
int run_journal_tests();
int run_replay_tests();
int run_market_tests();
int run_replay_property_tests();

int main() {
  using Suite = int (*)();
  constexpr Suite suites[] = {
      run_ring_buffer_tests,      run_event_tests,     run_codec_tests,
      run_ring_concurrency_tests, run_synthetic_tests, run_sequence_tests,
      run_journal_tests,          run_replay_tests,    run_market_tests,
      run_replay_property_tests,
  };
  try {
    for (const Suite suite : suites) {
      if (suite() != 0) {
        return 1;
      }
    }
    std::cout << "[PASS] all SET-PULSE unit tests (SYNTHETIC)\n";
    return 0;
  } catch (const std::exception &error) {
    std::fprintf(stderr, "[FAIL] uncaught test exception: %s\n", error.what());
    return 1;
  }
}
