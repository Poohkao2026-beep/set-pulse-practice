#pragma once

#include "setpulse/journal.hpp"

#include <cstdint>

namespace setpulse {

std::uint64_t replay_digest(const RecoveredJournal &journal) noexcept;

} // namespace setpulse
