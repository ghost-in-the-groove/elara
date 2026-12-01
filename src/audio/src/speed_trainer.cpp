// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/audio/sequence.hpp>
#include <ghostnote/audio/speed_trainer.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ghostnote::audio {

namespace {

constexpr int kMinPercent = static_cast<int>(kMinSpeed * 100);
constexpr int kMaxPercent = static_cast<int>(kMaxSpeed * 100);

struct Steps {
    int from;
    int to;
    std::uint64_t step;
    std::uint64_t every;
    std::uint64_t distance; ///< from `from` to `to`, in percent
};

Steps steps(const SpeedTrainer& trainer) noexcept {
    const int from = std::clamp(trainer.from, kMinPercent, kMaxPercent);
    const int to = std::clamp(trainer.to, kMinPercent, kMaxPercent);
    return {.from = from,
            .to = to,
            .step = static_cast<std::uint64_t>(std::max(trainer.step, 1)),
            .every = static_cast<std::uint64_t>(std::max(trainer.every, 1)),
            .distance = static_cast<std::uint64_t>(std::abs(to - from))};
}

} // namespace

int trainerSpeed(const SpeedTrainer& trainer, std::uint64_t pass) noexcept {
    const Steps s = steps(trainer);
    // A change is at least 1 %, so as many changes as the distance get there
    // whatever the step: no product to overflow on a very long session.
    const std::uint64_t changes = pass / s.every;
    const std::uint64_t moved =
        changes >= s.distance ? s.distance : std::min(changes * s.step, s.distance);
    const auto signedMoved = static_cast<int>(moved);
    return s.to >= s.from ? s.from + signedMoved : s.from - signedMoved;
}

std::uint64_t trainerLength(const SpeedTrainer& trainer) noexcept {
    const Steps s = steps(trainer);
    return ((s.distance + s.step - 1) / s.step) * s.every;
}

} // namespace ghostnote::audio
