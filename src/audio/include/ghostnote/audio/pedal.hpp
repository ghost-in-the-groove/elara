// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

// Foot pedals that play, pause and turn pages through MIDI (ADR-0199): what a
// pedal sends when pressed, and which action each press asks for.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace ghostnote::audio {

/// A MIDI message as a device sends it: the status byte, then up to two data
/// bytes (0 where the message has fewer).
struct MidiMessage {
    std::uint8_t status = 0;
    std::uint8_t data1 = 0;
    std::uint8_t data2 = 0;

    /// "B0 40 7F": the bytes in hexadecimal, as MIDI monitors show them.
    [[nodiscard]] std::string toString() const;
    /// Two or three bytes in hexadecimal separated by spaces, a status byte
    /// first; nothing for anything else.
    [[nodiscard]] static std::optional<MidiMessage> parse(std::string_view text);

    friend bool operator==(const MidiMessage&, const MidiMessage&) = default;
};

/// What a pedal can do.
enum class PedalAction : std::uint8_t { PlayPause, NextPage, PreviousPage };

inline constexpr std::array kPedalActions{PedalAction::PlayPause, PedalAction::NextPage,
                                          PedalAction::PreviousPage};

/// "play-pause", "next-page", "previous-page".
[[nodiscard]] std::string_view pedalActionName(PedalAction action) noexcept;
[[nodiscard]] std::optional<PedalAction> pedalActionNamed(std::string_view name) noexcept;

/// What a pedal sends when it is pressed, on one channel (0 to 15): a
/// controller going to 64 or above (a sustain pedal, most page turners), a
/// note starting, or a program change.
struct PedalTrigger {
    enum class Kind : std::uint8_t { Controller, Note, Program };

    Kind kind = Kind::Controller;
    std::uint8_t number = 0; // the controller, the note or the program, 0 to 127
    std::uint8_t channel = 0;

    /// "cc 64 ch 1", "note 60 ch 10", "program 3 ch 1": the channel from 1.
    [[nodiscard]] std::string toString() const;
    /// What toString() writes; nothing for anything else.
    [[nodiscard]] static std::optional<PedalTrigger> parse(std::string_view text);

    friend bool operator==(const PedalTrigger&, const PedalTrigger&) = default;
};

/// The trigger `message` presses: a controller at 64 or above, a note-on with
/// a velocity, a program change. Nothing for a release (a controller below
/// 64, a note-off) or any other message.
[[nodiscard]] std::optional<PedalTrigger> pressOf(const MidiMessage& message) noexcept;

/// Which trigger asks for each action, and the presses a stream of messages
/// makes: a controller presses once as it goes to 64 or above and must go
/// below again before it presses again, as a pedal held down sends the same
/// value over and over and an expression pedal sends every value on its way.
class PedalMap {
public:
    /// `trigger` asks for `action` from now on, in place of what did, and of
    /// any other action it asked for.
    void bind(PedalAction action, PedalTrigger trigger) noexcept;
    void unbind(PedalAction action) noexcept;
    [[nodiscard]] std::optional<PedalTrigger> trigger(PedalAction action) const noexcept;

    /// The action `message` asks for, if it presses a trigger bound to one.
    [[nodiscard]] std::optional<PedalAction> take(const MidiMessage& message) noexcept;

    friend bool operator==(const PedalMap& a, const PedalMap& b) noexcept {
        return a.triggers_ == b.triggers_;
    }

private:
    std::array<std::optional<PedalTrigger>, kPedalActions.size()> triggers_{};
    std::array<bool, kPedalActions.size()> down_{}; // a controller at 64 or above
};

} // namespace ghostnote::audio
