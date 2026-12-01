#include "setpulse/sequence.hpp"

#include <iostream>

int run_sequence_tests() {
  setpulse::SequenceIntegrityEngine engine;
  if (engine.observe(100U) != setpulse::SequenceClassification::InSequence) {
    std::cerr << "[FAIL] initial sequence\n";
    return 1;
  }
  if (engine.observe(101U) != setpulse::SequenceClassification::InSequence) {
    std::cerr << "[FAIL] in-sequence 101\n";
    return 1;
  }
  if (engine.observe(101U) != setpulse::SequenceClassification::Duplicate) {
    std::cerr << "[FAIL] duplicate 101\n";
    return 1;
  }
  if (engine.observe(103U) != setpulse::SequenceClassification::Gap) {
    std::cerr << "[FAIL] gap 103\n";
    return 1;
  }
  if (engine.observe(102U) != setpulse::SequenceClassification::InSequence) {
    std::cerr << "[FAIL] recovery 102\n";
    return 1;
  }
  engine.reset(200U);
  if (engine.state() != setpulse::IntegrityState::Synchronized)
    return 1;
  std::cout << "[PASS] sequence gap duplicate reset classification (SYNTHETIC)\n";
  return 0;
}
