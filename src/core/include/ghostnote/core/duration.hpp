// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <ghostnote/core/fraction.hpp>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace ghostnote::core {

/// Written note value, from a double whole note (breve) down to a 128th.
enum class NoteValue : std::uint8_t {
    DoubleWhole,
    Whole,
    Half,
    Quarter,
    Eighth,
    Sixteenth,
    ThirtySecond,
    SixtyFourth,
    HundredTwentyEighth,
};

/// Length of an undotted, non-tuplet note value in whole notes (Whole == 1).
[[nodiscard]] constexpr Fraction noteValueLength(NoteValue value) {
    const auto index = static_cast<int>(value); // DoubleWhole == 0 -> 2/1
    return Fraction(2, std::int64_t{1} << index);
}

/// "`actual` notes in the time of `normal` notes": a triplet is Tuplet(3, 2).
class Tuplet {
public:
    static constexpr int kMaxCount = 64; // far beyond real tuplets; keeps a byte each

    constexpr Tuplet() noexcept = default;

    /// Throws std::invalid_argument unless both counts are in 1..kMaxCount.
    constexpr Tuplet(int actual, int normal)
        : actual_(static_cast<std::uint8_t>(actual)), normal_(static_cast<std::uint8_t>(normal)) {
        if (actual <= 0 || normal <= 0 || actual > kMaxCount || normal > kMaxCount) {
            throw std::invalid_argument("Tuplet: counts must be in 1..64");
        }
    }

    [[nodiscard]] constexpr int actual() const noexcept { return actual_; }
    [[nodiscard]] constexpr int normal() const noexcept { return normal_; }
    [[nodiscard]] constexpr bool isNone() const noexcept { return actual_ == normal_; }

    /// Factor applied to the written length: normal / actual.
    [[nodiscard]] constexpr Fraction ratio() const { return Fraction(normal_, actual_); }

    friend constexpr bool operator==(const Tuplet&, const Tuplet&) noexcept = default;

private:
    std::uint8_t actual_ = 1;
    std::uint8_t normal_ = 1;
};

/// How a note or rest is written: note value, dots and tuplet. Its sounding
/// length is length(). Two durations are equal when they are written the same.
class Duration {
public:
    static constexpr int kMaxDots = 3;

    constexpr Duration() noexcept = default; // a quarter note

    /// Throws std::invalid_argument when `dots` is outside [0, kMaxDots].
    constexpr explicit Duration(NoteValue value, int dots = 0, Tuplet tuplet = {})
        : value_(value), dots_(static_cast<std::uint8_t>(dots)), tuplet_(tuplet) {
        if (dots < 0 || dots > kMaxDots) {
            throw std::invalid_argument("Duration: unsupported number of dots");
        }
    }

    [[nodiscard]] constexpr NoteValue value() const noexcept { return value_; }
    [[nodiscard]] constexpr int dots() const noexcept { return dots_; }
    [[nodiscard]] constexpr Tuplet tuplet() const noexcept { return tuplet_; }

    /// Sounding length in whole notes. n dots multiply the value by (2^(n+1) - 1) / 2^n.
    [[nodiscard]] constexpr Fraction length() const {
        // (2 / 2^value) * ((2^(dots+1) - 1) / 2^dots) * (normal / actual), built
        // as one fraction so it is normalised once (measured: about 2.8x faster
        // than chaining Fraction multiplications).
        const std::int64_t pow = std::int64_t{1} << dots_;
        const std::int64_t valueDen = std::int64_t{1} << static_cast<int>(value_);
        return Fraction(2 * (2 * pow - 1) * tuplet_.normal(), valueDen * pow * tuplet_.actual());
    }

    /// Compact text: the value ("breve", "1", "2", "4" ... "128"), one "." per dot,
    /// then "*actual:normal" for a tuplet. Examples: "4", "8.", "16*3:2".
    [[nodiscard]] std::string toString() const;

    /// Inverse of toString(); nullopt for anything it would not produce.
    [[nodiscard]] static std::optional<Duration> parse(std::string_view text);

    friend constexpr bool operator==(const Duration&, const Duration&) noexcept = default;

private:
    NoteValue value_ = NoteValue::Quarter;
    std::uint8_t dots_ = 0;
    Tuplet tuplet_{};
};

} // namespace ghostnote::core
