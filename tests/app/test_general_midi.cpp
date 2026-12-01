// SPDX-License-Identifier: AGPL-3.0-or-later
// The General MIDI sounds as the interface names them (ADR-0206).
#include <ghostnote/core/instrument.hpp>

#include "general_midi.hpp"
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <catch2/catch_test_macros.hpp>

using ghostnote::app::generalMidiSounds;
using ghostnote::app::soundFamily;
using ghostnote::app::soundName;

namespace {

QString latin1(std::string_view text) {
    return QString::fromLatin1(text.data(), static_cast<qsizetype>(text.size()));
}

} // namespace

TEST_CASE("general MIDI: the interface names every program as the core does") {
    // Without a translation the names are the core's, so the two tables agree.
    for (int program = 0; program < 128; ++program) {
        INFO(program);
        CHECK(soundName(program) == latin1(ghostnote::core::generalMidiName(program)));
        CHECK(soundFamily(program) == latin1(ghostnote::core::generalMidiFamily(program)));
    }
    CHECK(soundName(-1).isEmpty());
    CHECK(soundName(128).isEmpty());
    CHECK(soundFamily(128).isEmpty());
}

TEST_CASE("general MIDI: the menus list 16 families of 8 in order") {
    const QVariantList families = generalMidiSounds();
    REQUIRE(families.size() == 16);
    int expected = 0;
    for (const QVariant& family : families) {
        const QVariantMap map = family.toMap();
        const QVariantList programs = map.value(QStringLiteral("programs")).toList();
        REQUIRE(programs.size() == 8);
        CHECK(map.value(QStringLiteral("name")).toString() == soundFamily(expected));
        for (const QVariant& program : programs) {
            const QVariantMap one = program.toMap();
            CHECK(one.value(QStringLiteral("program")).toInt() == expected);
            CHECK(one.value(QStringLiteral("name")).toString() == soundName(expected));
            ++expected;
        }
    }
    CHECK(expected == 128);
}
