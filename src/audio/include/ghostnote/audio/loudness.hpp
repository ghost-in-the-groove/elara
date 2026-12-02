// SPDX-License-Identifier: AGPL-3.0-or-later
// Loudness as ITU-R BS.1770-4 measures it, integrated as EBU R 128 gates it
// (ADR-0252): what an export is normalised to besides its peak.
#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace ghostnote::audio {

/// Measures the integrated loudness of stereo audio fed to it block by block,
/// in LUFS: K-weighted, in blocks of 400 ms every 100 ms, those below
/// -70 LUFS left out and then those 10 LU below the loudness of the rest.
/// It holds one number for every 100 ms (80 KB for an hour), not the audio.
class LoudnessMeter {
public:
    explicit LoudnessMeter(double sampleRate);

    /// Adds interleaved stereo samples, any number of frames at a time.
    void add(std::span<const float> interleaved) noexcept;

    /// The integrated loudness of everything added, in LUFS; -inf when no
    /// block is loud enough to count (silence, or under 400 ms).
    [[nodiscard]] double integrated() const;

private:
    struct Biquad {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;
        double process(double x) noexcept {
            const double y = (b0 * x) + z1;
            z1 = (b1 * x) - (a1 * y) + z2;
            z2 = (b2 * x) - (a2 * y);
            return y;
        }
    };
    struct Channel {
        Biquad shelf;    // the head's effect: +4 dB above about 1.5 kHz
        Biquad highPass; // the RLB curve: little below 100 Hz
    };

    Channel left_{};
    Channel right_{};
    std::size_t stepFrames_; // 100 ms
    std::size_t framesInStep_ = 0;
    double stepEnergy_ = 0.0;     // the K-weighted squares of the step so far
    std::vector<double> steps_{}; // each 100 ms step's energy, both channels
};

/// The gain, as a factor, that brings audio of `peak` (largest magnitude) to
/// `targetDbfs`; 1 for silence.
[[nodiscard]] double peakGain(float peak, double targetDbfs) noexcept;

/// The gain that brings audio of `loudness` LUFS to `targetLufs`, but no
/// further than keeps its `peak` at `ceilingDbfs`; 1 for silence.
[[nodiscard]] double loudnessGain(double loudness, float peak, double targetLufs,
                                  double ceilingDbfs) noexcept;

} // namespace ghostnote::audio
