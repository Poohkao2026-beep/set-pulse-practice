#include "setpulse/codec.hpp"

#include <iostream>

int run_codec_tests() {
  const setpulse::TradeEvent trade{0x0102030405060708ULL, 9U, 42U, 0xaabbccddU, -5LL, 100U};
  const setpulse::TradePayload bytes = setpulse::encode_trade(trade);

  // Least-significant byte first, regardless of host byte order.
  if (bytes[0] != 0x08U || bytes[7] != 0x01U || bytes[24] != 0xddU || bytes[27] != 0xaaU) {
    std::cerr << "[FAIL] codec writes little-endian fields\n";
    return 1;
  }

  const setpulse::TradeEvent decoded = setpulse::decode_trade(bytes.data());
  if (decoded.wall_clock_ns != trade.wall_clock_ns || decoded.monotonic_ns != trade.monotonic_ns ||
      decoded.source_sequence != trade.source_sequence ||
      decoded.instrument_id != trade.instrument_id || decoded.price_ticks != trade.price_ticks ||
      decoded.quantity != trade.quantity) {
    std::cerr << "[FAIL] codec round trip\n";
    return 1;
  }
  std::cout << "[PASS] codec little-endian round trip (SYNTHETIC)\n";
  return 0;
}
