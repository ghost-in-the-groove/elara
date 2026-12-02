// SPDX-License-Identifier: AGPL-3.0-or-later
#include "score_document.hpp"
#include "score_page.hpp"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSizeF>
#include <QString>
#include <catch2/catch_test_macros.hpp>

using ghostnote::app::ScoreDocument;
using ghostnote::app::ScorePage;

namespace {

template <typename Done>
bool settle(Done done) {
    QElapsedTimer clock;
    clock.start();
    while (!done() && clock.elapsed() < 5000) {
        QCoreApplication::processEvents();
    }
    return done();
}

} // namespace

// As a window opens, the zoom it had is put back over a few frames: a page
// whose size changes while its first paint is on its way keeps that paint,
// shows it when it comes and paints again once the size has settled, instead
// of starting a paint each frame and throwing each away for the next.
TEST_CASE("Score page: a size changing during its first paint waits for it to settle", "[app]") {
    ScoreDocument document;
    document.newSong(QStringLiteral("electric-guitar"));
    REQUIRE(settle([&] { return !document.busy() && document.pageCount() > 0; }));
    QQuickWindow window;
    ScorePage page(window.contentItem());
    page.setDocument(&document);
    page.setIndex(0);
    const int paints = ScorePage::paintCount();
    page.setSize(QSizeF(400.0, 566.0));
    REQUIRE(ScorePage::paintingCount() == 1);
    for (int frame = 1; frame <= 5; ++frame) {
        const double width = 400.0 + (80.0 * frame);
        page.setSize(QSizeF(width, width * 1.415));
    }
    CHECK(ScorePage::paintingCount() == 1);

    // The first paint is shown, at the size it was started at.
    REQUIRE(settle([&] { return page.painted(); }));
    CHECK(ScorePage::paintCount() == paints + 1);

    // Then the page is painted once more, at the size it settled at.
    REQUIRE(settle(
        [&] { return ScorePage::paintCount() == paints + 2 && ScorePage::paintingCount() == 0; }));
    QElapsedTimer quiet;
    quiet.start();
    while (quiet.elapsed() < 300) {
        QCoreApplication::processEvents();
    }
    CHECK(ScorePage::paintCount() == paints + 2);
    CHECK(ScorePage::paintingCount() == 0);
}
