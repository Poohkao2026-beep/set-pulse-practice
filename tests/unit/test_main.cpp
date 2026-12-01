#include <cstddef>
#include <cstdio>
#include <exception>
#include <iostream>

int run_ring_buffer_tests();
int run_event_tests();
int run_ring_concurrency_tests();
int run_synthetic_tests();
int run_sequence_tests();
int run_journal_tests();
int run_replay_tests();
int run_market_tests();
int run_replay_property_tests();

int main() {
  try {
    if (run_ring_buffer_tests() != 0) {
      return 1;
    }
    if (run_event_tests() != 0) {
      return 1;
    }
    if (run_ring_concurrency_tests() != 0) {
      return 1;
    }
    if (run_synthetic_tests() != 0) {
      return 1;
    }
    if (run_sequence_tests() != 0) {
      return 1;
    }
    if (run_journal_tests() != 0) {
      return 1;
    }
    if (run_replay_tests() != 0) {
      return 1;
    }
    if (run_market_tests() != 0) {
      return 1;
    }
    if (run_replay_property_tests() != 0) {
      return 1;
    }
    std::cout << "[PASS] all SET-PULSE unit tests (SYNTHETIC)\n";
    return 0;
  } catch (const std::exception &error) {
    std::fprintf(stderr, "[FAIL] uncaught test exception: %s\n", error.what());
    return 1;
  }
}
