// SPDX-License-Identifier: AGPL-3.0-or-later
// Foot pedals through MIDI (ADR-0199): what a press is, and which action each
// press asks for.
#include <ghostnote/audio/pedal.hpp>

#include <catch2/catch_test_macros.hpp>

#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

using ghostnote::audio::MidiMessage;
using ghostnote::audio::PedalAction;
using ghostnote::audio::pedalActionName;
using ghostnote::audio::pedalActionNamed;
using ghostnote::audio::PedalMap;
using ghostnote::audio::PedalTrigger;
using ghostnote::audio::pressOf;
using Kind = ghostnote::audio::PedalTrigger::Kind;

namespace {

MidiMessage message(const char* text) {
    const auto parsed = MidiMessage::parse(text);
    REQUIRE(parsed.has_value());
    return *parsed;
}

PedalTrigger trigger(const char* text) {
    const auto parsed = PedalTrigger::parse(text);
    REQUIRE(parsed.has_value());
    return *parsed;
}

// The actions `messages` ask for, by name, one per press.
std::vector<std::string> actions(PedalMap& map, std::initializer_list<const char*> messages) {
    std::vector<std::string> out;
    for (const char* text : messages) {
        if (const auto action = map.take(message(text))) {
            out.emplace_back(pedalActionName(*action));
        }
    }
    return out;
}

} // namespace

TEST_CASE("Pedal: messages and triggers read and written", "[audio][pedal]") {
    CHECK(message("B0 40 7F") == MidiMessage{.status = 0xB0, .data1 = 0x40, .data2 = 0x7F});
    CHECK(message("b9 43 00").toString() == "B9 43 00");
    CHECK(message("C0 03").toString() == "C0 03"); // a program change has one data byte
    CHECK_FALSE(MidiMessage::parse("C0 03 00").has_value());
    CHECK_FALSE(MidiMessage::parse("40 7F").has_value());    // no status byte
    CHECK_FALSE(MidiMessage::parse("F8").has_value());       // a system message
    CHECK_FALSE(MidiMessage::parse("B0 80 00").has_value()); // a data byte above 127
    CHECK_FALSE(MidiMessage::parse("B0 40").has_value());
    CHECK_FALSE(MidiMessage::parse("").has_value());

    CHECK(trigger("cc 64 ch 1") ==
          PedalTrigger{.kind = Kind::Controller, .number = 64, .channel = 0});
    CHECK(trigger("note 60 ch 10").toString() == "note 60 ch 10");
    CHECK(trigger("program 3 ch 16").channel == 15);
    CHECK_FALSE(PedalTrigger::parse("cc 128 ch 1").has_value());
    CHECK_FALSE(PedalTrigger::parse("cc 64 ch 0").has_value());
    CHECK_FALSE(PedalTrigger::parse("cc 64 ch 17").has_value());
    CHECK_FALSE(PedalTrigger::parse("cc 64").has_value());
    CHECK_FALSE(PedalTrigger::parse("pitch 64 ch 1").has_value());

    CHECK(pedalActionName(PedalAction::NextPage) == "next-page");
    CHECK(pedalActionNamed("play-pause") == PedalAction::PlayPause);
    CHECK_FALSE(pedalActionNamed("rewind").has_value());
}

TEST_CASE("Pedal: a press is a controller going down, a note starting or a program",
          "[audio][pedal]") {
    CHECK(pressOf(message("B0 40 7F")) == trigger("cc 64 ch 1"));
    CHECK(pressOf(message("B0 40 40")) == trigger("cc 64 ch 1")); // 64 is down
    CHECK_FALSE(pressOf(message("B0 40 3F")).has_value());        // below 64 is up
    CHECK(pressOf(message("99 24 64")) == trigger("note 36 ch 10"));
    CHECK_FALSE(pressOf(message("99 24 00")).has_value()); // a note-on at 0 is a note-off
    CHECK_FALSE(pressOf(message("89 24 40")).has_value());
    CHECK(pressOf(message("C2 05")) == trigger("program 5 ch 3"));
    CHECK_FALSE(pressOf(message("E0 00 40")).has_value()); // pitch bend
}

TEST_CASE("Pedal: each press asks for its action once", "[audio][pedal]") {
    PedalMap map;
    CHECK(actions(map, {"B0 40 7F"}).empty()); // nothing bound yet
    map.bind(PedalAction::PlayPause, trigger("cc 64 ch 1"));
    map.bind(PedalAction::NextPage, trigger("note 60 ch 1"));
    map.bind(PedalAction::PreviousPage, trigger("program 2 ch 1"));

    // A pedal held down sends its value again; it presses once until it is up.
    CHECK(actions(map, {"B0 40 7F", "B0 40 7F", "B0 40 00", "B0 40 7F"}) ==
          std::vector<std::string>{"play-pause", "play-pause"});
    // An expression pedal sweeping through 64 presses as it crosses.
    CHECK(actions(map, {"B0 40 00", "B0 40 20", "B0 40 50", "B0 40 70", "B0 40 30", "B0 40 70"}) ==
          std::vector<std::string>{"play-pause", "play-pause"});
    CHECK(actions(map, {"90 3C 64", "80 3C 00", "90 3C 00", "C0 02", "C0 03"}) ==
          std::vector<std::string>{"next-page", "previous-page"});
    // Another channel, another controller or a release asks for nothing.
    CHECK(actions(map, {"B1 40 7F", "B0 41 7F", "91 3C 64"}).empty());
}

TEST_CASE("Pedal: a trigger asks for one action at a time", "[audio][pedal]") {
    PedalMap map;
    map.bind(PedalAction::PlayPause, trigger("cc 64 ch 1"));
    map.bind(PedalAction::NextPage, trigger("cc 64 ch 1"));
    CHECK_FALSE(map.trigger(PedalAction::PlayPause).has_value());
    CHECK(map.trigger(PedalAction::NextPage) == trigger("cc 64 ch 1"));
    CHECK(actions(map, {"B0 40 7F"}) == std::vector<std::string>{"next-page"});

    map.unbind(PedalAction::NextPage);
    CHECK(actions(map, {"B0 40 00", "B0 40 7F"}).empty());
    CHECK(map == PedalMap{});
}
