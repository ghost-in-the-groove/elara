// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/audio/pedal.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace ghostnote::audio {

namespace {

constexpr std::uint8_t kNoteOn = 0x90;
constexpr std::uint8_t kController = 0xB0;
constexpr std::uint8_t kProgram = 0xC0;
constexpr std::uint8_t kChannelPressure = 0xD0;
constexpr std::uint8_t kPressed = 64; // a controller at this value or above is down

std::uint8_t kindOf(std::uint8_t status) {
    return static_cast<std::uint8_t>(status & 0xF0U);
}

std::uint8_t channelOf(std::uint8_t status) {
    return static_cast<std::uint8_t>(status & 0x0FU);
}

// The words of `text` between spaces.
std::vector<std::string_view> words(std::string_view text) {
    std::vector<std::string_view> out;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t start = text.find_first_not_of(' ', at);
        if (start == std::string_view::npos) {
            break;
        }
        const std::size_t end = std::min(text.find(' ', start), text.size());
        out.push_back(text.substr(start, end - start));
        at = end;
    }
    return out;
}

// `word` as a whole number in `base` from 0 to `most`.
std::optional<unsigned> parseNumber(std::string_view word, int base, unsigned most) {
    unsigned value = 0;
    const char* end = word.data() + word.size();
    const auto [last, error] = std::from_chars(word.data(), end, value, base);
    if (word.empty() || error != std::errc{} || last != end || value > most) {
        return std::nullopt;
    }
    return value;
}

// The data bytes a channel message of this kind carries.
std::size_t dataBytes(std::uint8_t kind) {
    return kind == kProgram || kind == kChannelPressure ? 1 : 2;
}

constexpr std::array<std::string_view, kPedalActions.size()> kActionNames{"play-pause", "next-page",
                                                                          "previous-page"};

} // namespace

std::string MidiMessage::toString() const {
    if (dataBytes(kindOf(status)) == 1) {
        return std::format("{:02X} {:02X}", status, data1);
    }
    return std::format("{:02X} {:02X} {:02X}", status, data1, data2);
}

std::optional<MidiMessage> MidiMessage::parse(std::string_view text) {
    const std::vector<std::string_view> bytes = words(text);
    if (bytes.empty()) {
        return std::nullopt;
    }
    const auto status = parseNumber(bytes[0], 16, 0xEF);
    if (!status || *status < 0x80) {
        return std::nullopt; // a channel message's status byte
    }
    MidiMessage message{.status = static_cast<std::uint8_t>(*status)};
    if (bytes.size() != 1 + dataBytes(kindOf(message.status))) {
        return std::nullopt;
    }
    const auto first = parseNumber(bytes[1], 16, 0x7F);
    if (!first) {
        return std::nullopt;
    }
    message.data1 = static_cast<std::uint8_t>(*first);
    if (bytes.size() == 3) {
        const auto second = parseNumber(bytes[2], 16, 0x7F);
        if (!second) {
            return std::nullopt;
        }
        message.data2 = static_cast<std::uint8_t>(*second);
    }
    return message;
}

std::string_view pedalActionName(PedalAction action) noexcept {
    return kActionNames[static_cast<std::size_t>(action)];
}

std::optional<PedalAction> pedalActionNamed(std::string_view name) noexcept {
    for (std::size_t i = 0; i < kActionNames.size(); ++i) {
        if (kActionNames[i] == name) {
            return kPedalActions[i];
        }
    }
    return std::nullopt;
}

std::string PedalTrigger::toString() const {
    const std::string_view word = kind == Kind::Controller ? "cc"
                                  : kind == Kind::Note     ? "note"
                                                           : "program";
    return std::format("{} {} ch {}", word, number, channel + 1);
}

std::optional<PedalTrigger> PedalTrigger::parse(std::string_view text) {
    const std::vector<std::string_view> parts = words(text);
    if (parts.size() != 4 || parts[2] != "ch") {
        return std::nullopt;
    }
    PedalTrigger trigger;
    if (parts[0] == "cc") {
        trigger.kind = Kind::Controller;
    } else if (parts[0] == "note") {
        trigger.kind = Kind::Note;
    } else if (parts[0] == "program") {
        trigger.kind = Kind::Program;
    } else {
        return std::nullopt;
    }
    const auto value = parseNumber(parts[1], 10, 127);
    const auto channel = parseNumber(parts[3], 10, 16);
    if (!value || !channel || *channel == 0) {
        return std::nullopt;
    }
    trigger.number = static_cast<std::uint8_t>(*value);
    trigger.channel = static_cast<std::uint8_t>(*channel - 1);
    return trigger;
}

std::optional<PedalTrigger> pressOf(const MidiMessage& message) noexcept {
    const std::uint8_t channel = channelOf(message.status);
    switch (kindOf(message.status)) {
    case kController:
        if (message.data2 >= kPressed) {
            return PedalTrigger{.kind = PedalTrigger::Kind::Controller,
                                .number = message.data1,
                                .channel = channel};
        }
        return std::nullopt;
    case kNoteOn:
        if (message.data2 > 0) {
            return PedalTrigger{
                .kind = PedalTrigger::Kind::Note, .number = message.data1, .channel = channel};
        }
        return std::nullopt;
    case kProgram:
        return PedalTrigger{
            .kind = PedalTrigger::Kind::Program, .number = message.data1, .channel = channel};
    default:
        return std::nullopt;
    }
}

void PedalMap::bind(PedalAction action, PedalTrigger trigger) noexcept {
    for (std::size_t i = 0; i < triggers_.size(); ++i) {
        if (triggers_[i] == trigger) {
            triggers_[i].reset();
            down_[i] = false;
        }
    }
    const auto at = static_cast<std::size_t>(action);
    triggers_[at] = trigger;
    down_[at] = false;
}

void PedalMap::unbind(PedalAction action) noexcept {
    const auto at = static_cast<std::size_t>(action);
    triggers_[at].reset();
    down_[at] = false;
}

std::optional<PedalTrigger> PedalMap::trigger(PedalAction action) const noexcept {
    return triggers_[static_cast<std::size_t>(action)];
}

std::optional<PedalAction> PedalMap::take(const MidiMessage& message) noexcept {
    const std::uint8_t kind = kindOf(message.status);
    const std::uint8_t channel = channelOf(message.status);
    for (std::size_t i = 0; i < triggers_.size(); ++i) {
        const std::optional<PedalTrigger>& trigger = triggers_[i];
        if (!trigger || trigger->channel != channel || trigger->number != message.data1) {
            continue;
        }
        switch (trigger->kind) {
        case PedalTrigger::Kind::Controller:
            if (kind == kController) {
                const bool down = message.data2 >= kPressed;
                const bool pressed = down && !down_[i];
                down_[i] = down;
                if (pressed) {
                    return kPedalActions[i];
                }
            }
            break;
        case PedalTrigger::Kind::Note:
            if (kind == kNoteOn && message.data2 > 0) {
                return kPedalActions[i];
            }
            break;
        case PedalTrigger::Kind::Program:
            if (kind == kProgram) {
                return kPedalActions[i];
            }
            break;
        }
    }
    return std::nullopt;
}

} // namespace ghostnote::audio
