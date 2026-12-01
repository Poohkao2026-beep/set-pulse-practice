#pragma once

#include <cstdint>

namespace setpulse {

enum class IntegrityState : std::uint8_t {
  Initializing,
  Synchronized,
  GapDetected,
  Recovering,
  Degraded,
  Stopped
};

enum class SequenceClassification : std::uint8_t {
  InSequence,
  Duplicate,
  Gap,
  OutOfOrder,
  Reset,
  Corrupt
};

class SequenceIntegrityEngine {
public:
  void reset(std::uint64_t sequence) noexcept {
    expected_ = sequence;
    initialized_ = true;
    state_ = IntegrityState::Synchronized;
  }

  SequenceClassification observe(std::uint64_t sequence) noexcept {
    if (!initialized_) {
      initialized_ = true;
      expected_ = sequence + 1U;
      state_ = IntegrityState::Synchronized;
      return SequenceClassification::InSequence;
    }
    if (sequence == expected_) {
      ++expected_;
      state_ = IntegrityState::Synchronized;
      return SequenceClassification::InSequence;
    }
    if (sequence == expected_ - 1) {
      state_ = IntegrityState::Degraded;
      return SequenceClassification::Duplicate;
    }
    if (sequence < expected_) {
      state_ = IntegrityState::GapDetected;
      return SequenceClassification::OutOfOrder;
    }
    state_ = IntegrityState::GapDetected;
    return SequenceClassification::Gap;
  }

  IntegrityState state() const noexcept { return state_; }
  std::uint64_t expected_sequence() const noexcept { return expected_; }

private:
  IntegrityState state_ = IntegrityState::Initializing;
  std::uint64_t expected_ = 0;
  bool initialized_ = false;
};

} // namespace setpulse
