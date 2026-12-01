// SPDX-License-Identifier: AGPL-3.0-or-later
// A foot pedal in the window (ADR-0199): each action learned from one press
// of the pedal, then asked for once per press; no MIDI input is opened until
// one is chosen.
#include <ghostnote/audio/pedal.hpp>

#include "pedal_controller.hpp"
#include <QObject>
#include <QString>
#include <QStringList>
#include <catch2/catch_test_macros.hpp>

#include <initializer_list>
#include <string>

namespace {

using ghostnote::audio::MidiMessage;

// Each message of `messages` received from the pedal.
void press(PedalController& pedal, std::initializer_list<const char*> messages) {
    for (const char* text : messages) {
        const auto message = MidiMessage::parse(text);
        REQUIRE(message.has_value());
        pedal.receive(*message);
    }
}

std::string trigger(const PedalController& pedal, const char* action) {
    return pedal.triggers().value(QString::fromUtf8(action)).toString().toStdString();
}

} // namespace

TEST_CASE("pedal: each action learned from a press, then asked for once a press") {
    PedalController pedal;
    QStringList asked;
    QObject::connect(&pedal, &PedalController::pressed,
                     [&asked](const QString& action) { asked.append(action); });

    // Nothing is bound yet.
    press(pedal, {"B0 40 7F", "B0 40 00"});
    CHECK(asked.isEmpty());
    CHECK(trigger(pedal, "play-pause").empty());

    // Learned from the first press, not from a release; the pedal still held
    // asks for nothing until it has come up.
    pedal.learn(QStringLiteral("play-pause"));
    CHECK(pedal.learning() == QStringLiteral("play-pause"));
    press(pedal, {"B0 40 00"});
    CHECK(pedal.learning() == QStringLiteral("play-pause"));
    press(pedal, {"B0 40 7F"});
    CHECK(pedal.learning().isEmpty());
    CHECK(trigger(pedal, "play-pause") == "cc 64 ch 1");
    press(pedal, {"B0 40 7F"});
    CHECK(asked.isEmpty());
    press(pedal, {"B0 40 00", "B0 40 7F", "B0 40 7F", "B0 40 00"});
    CHECK(asked == QStringList{QStringLiteral("play-pause")});

    // The same pedal learned for another action leaves the first.
    pedal.learn(QStringLiteral("next-page"));
    press(pedal, {"B0 40 7F"});
    CHECK(trigger(pedal, "play-pause").empty());
    CHECK(trigger(pedal, "next-page") == "cc 64 ch 1");
    press(pedal, {"B0 40 00", "B0 40 7F"});
    CHECK(asked.back() == QStringLiteral("next-page"));

    // A note for the page before.
    pedal.learn(QStringLiteral("previous-page"));
    press(pedal, {"99 24 64", "89 24 00", "99 24 64"});
    CHECK(trigger(pedal, "previous-page") == "note 36 ch 10");
    CHECK(asked.back() == QStringLiteral("previous-page"));
    CHECK(asked.size() == 3);

    // Cleared, it asks for nothing; learning stops when cancelled, and an
    // action that is not one is never learned.
    pedal.clear(QStringLiteral("previous-page"));
    press(pedal, {"99 24 64"});
    CHECK(asked.size() == 3);
    pedal.learn(QStringLiteral("next-page"));
    pedal.cancelLearning();
    CHECK(pedal.learning().isEmpty());
    pedal.learn(QStringLiteral("rewind"));
    CHECK(pedal.learning().isEmpty());
}

TEST_CASE("pedal: no input opens until one is chosen, and one not connected says so") {
    PedalController pedal;
    CHECK_FALSE(pedal.listening());
    CHECK(pedal.input().isEmpty());
    CHECK(pedal.errorMessage().isEmpty());

    pedal.setInput(QStringLiteral("no-such-input"));
    CHECK_FALSE(pedal.listening());
    CHECK(pedal.inputName().isEmpty());
    CHECK(pedal.errorMessage().toStdString() == "The MIDI input is not connected.");

    pedal.setInput(QString());
    CHECK(pedal.errorMessage().isEmpty());
}
