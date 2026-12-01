// SPDX-License-Identifier: AGPL-3.0-or-later
// The speed trainer (ADR-0195): a loop played pass after pass at a speed that
// steps towards another, up to work a passage up to tempo, or down.
#pragma once

#include <cstdint>

namespace ghostnote::audio {

/// The speeds of the passes of a loop: `from` % for the first `every` passes,
/// then a step of `step` % towards `to` every `every` passes, and `to` once
/// there. `to` below `from` slows the loop down instead.
struct SpeedTrainer {
    int from = 50; ///< the speed of the first pass, in percent
    int to = 100;  ///< the speed it steps towards and stays at
    int step = 5;  ///< how far each change goes, in percent
    int every = 1; ///< passes played at each speed

    friend bool operator==(const SpeedTrainer&, const SpeedTrainer&) = default;
};

/// The speed of pass `pass` (0 the first), in percent. `from` and `to` are
/// taken within the speeds a sequence plays at (kMinSpeed to kMaxSpeed); a
/// step or an `every` below 1 is 1.
[[nodiscard]] int trainerSpeed(const SpeedTrainer& trainer, std::uint64_t pass) noexcept;

/// The first pass played at `to`: how many passes the trainer takes to get
/// there (0 when `from` is `to`).
[[nodiscard]] std::uint64_t trainerLength(const SpeedTrainer& trainer) noexcept;

} // namespace ghostnote::audio
