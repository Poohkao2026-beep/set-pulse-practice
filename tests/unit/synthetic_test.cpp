#include "setpulse/synthetic.hpp"

#include <iostream>
#include <vector>

int run_synthetic_tests() {
  const std::vector<std::uint8_t> first = setpulse::generate_synthetic_trades(42U, 1000U);
  const std::vector<std::uint8_t> second = setpulse::generate_synthetic_trades(42U, 1000U);
  if (first != second) {
    std::cerr << "[FAIL] same synthetic seed produced different bytes\n";
    return 1;
  }
  if (first.size() != 44000U) {
    std::cerr << "[FAIL] synthetic canonical size mismatch\n";
    return 1;
  }
  std::cout << "[PASS] synthetic seed 42 byte-identical output (SYNTHETIC)\n";
  return 0;
}
