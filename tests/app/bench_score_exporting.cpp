// SPDX-License-Identifier: AGPL-3.0-or-later
// Export benchmarks: hidden from CTest, run by `python scripts/ghostnote.py bench`.
// How long an export holds the interface thread, against how long it takes
// to reach the disk, on the large song of the benchmarks.
#include <ghostnote/io/native_format.hpp>

#include "../bench/bench_songs.hpp"
#include "score_document.hpp"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QUrl>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <utility>
#include <vector>

namespace {

using ghostnote::app::ScoreDocument;

// Runs `start` (one export) `runs` times and prints the median and the
// longest time it held the calling thread, and the median time until the
// export was reported done.
void measure(ScoreDocument& score, const char* what, const std::function<void()>& start) {
    constexpr int runs = 5;
    std::vector<double> held;
    std::vector<double> done;
    for (int run = 0; run < runs; ++run) {
        bool finished = false;
        bool failed = false;
        const auto onReport =
            QObject::connect(&score, &ScoreDocument::report,
                             [&finished](const QString& /*message*/,
                                         const QStringList& /*details*/) { finished = true; });
        const auto onFailed =
            QObject::connect(&score, &ScoreDocument::editFailed, [&](const QString& /*why*/) {
                finished = true;
                failed = true;
            });
        QElapsedTimer clock;
        clock.start();
        start();
        held.push_back(static_cast<double>(clock.nsecsElapsed()) / 1e6);
        while (!finished && clock.elapsed() < 60000) {
            QCoreApplication::processEvents();
        }
        done.push_back(static_cast<double>(clock.nsecsElapsed()) / 1e6);
        QObject::disconnect(onReport);
        QObject::disconnect(onFailed);
        REQUIRE(finished);
        REQUIRE_FALSE(failed);
    }
    const auto median = [](std::vector<double> values) {
        std::ranges::sort(values);
        return values[values.size() / 2];
    };
    std::printf("%s: interface thread held %.3f ms (median), %.3f ms (longest); "
                "written after %.1f ms (median)\n",
                what, median(held), std::ranges::max(held), median(done));
}

} // namespace

TEST_CASE("Export benchmarks", "[!benchmark][app][.]") {
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString source = folder.filePath(QStringLiteral("large.ghost"));
    ghostnote::io::saveNative(ghostnote::bench::largeSong(),
                              std::filesystem::path(source.toStdU16String()));
    ScoreDocument score;
    score.open(QUrl::fromLocalFile(source));
    const auto ready = [&score] {
        return score.status() == ScoreDocument::Status::Ready && !score.busy() &&
               score.pageCount() > 0;
    };
    QElapsedTimer clock;
    clock.start();
    while (!ready() && clock.elapsed() < 60000) {
        QCoreApplication::processEvents();
    }
    REQUIRE(ready());
    REQUIRE(score.song()->trackCount() == 20);

    const auto file = [&folder](const char* name) {
        return QUrl::fromLocalFile(folder.filePath(QString::fromLatin1(name)));
    };
    measure(score, "export the large song as MusicXML",
            [&] { score.exportMusicXml(file("large.musicxml")); });
    measure(score, "export the large song as .mxl",
            [&] { score.exportMusicXml(file("large.mxl")); });
    measure(score, "export the large song as MIDI", [&] { score.exportMidi(file("large.mid")); });
    // Rendered through the built-in synthesizer into a 16-bit WAV file: the
    // 1000 s of the song (ADR-0250).
    measure(score, "export the large song as audio", [&] { score.exportAudio(file("large.wav")); });
}
