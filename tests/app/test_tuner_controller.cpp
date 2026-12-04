// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/audio/microphone_input.hpp>

#include "tuner_controller.hpp"
#include <QString>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>

#include <expected>
#include <memory>
#include <string>

namespace {

// An input that is not there: it opens nothing, says why, and counts how
// often it was asked.
struct MissingInput {
    int asked = 0;
    std::string reason = "no input device";

    TunerController::InputOpener opener() {
        return
            [this]()
                -> std::expected<std::unique_ptr<ghostnote::audio::MicrophoneInput>, std::string> {
                ++asked;
                return std::unexpected(reason);
            };
    }
};

} // namespace

TEST_CASE("tuner: an input that does not open says why, and is asked again on retry") {
    MissingInput input;
    TunerController tuner(input.opener());

    // Closed, it asks for nothing, and a retry does not open it.
    tuner.retry();
    CHECK(input.asked == 0);
    CHECK(tuner.errorMessage().isEmpty());

    tuner.setActive(true);
    CHECK(input.asked == 1);
    CHECK_FALSE(tuner.listening());
    CHECK(tuner.errorMessage() == QStringLiteral("no input device"));

    // Retried, it asks again and says the new reason.
    input.reason = "access denied";
    tuner.retry();
    CHECK(input.asked == 2);
    CHECK_FALSE(tuner.listening());
    CHECK(tuner.errorMessage() == QStringLiteral("access denied"));

    tuner.setActive(false);
    tuner.retry();
    CHECK(input.asked == 2);
}

TEST_CASE("tuner: the reference A4 is remembered for the next start only when asked") {
    const QTemporaryDir dir;
    const QString settings = dir.filePath(QStringLiteral("settings.ini"));
    MissingInput input;
    {
        // Checks and screenshots leave the person's A4 alone.
        TunerController check(input.opener());
        check.setSettingsFile(settings);
        check.setA4(432);
    }
    {
        TunerController first(input.opener());
        first.setSettingsFile(settings);
        first.setRemember(true);
        CHECK(first.a4() == 440);
        first.setA4(442);
    }
    TunerController next(input.opener());
    next.setSettingsFile(settings);
    CHECK(next.a4() == 440); // read only once it remembers
    next.setRemember(true);
    CHECK(next.remember());
    CHECK(next.a4() == 442);
}
