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

// The view zooms over a few frames: a page whose size changes while its
// first paint is on its way keeps that paint, shows it when it comes and
// ends painted at the size it settled at, instead of starting a paint each
// frame and throwing each away for the next.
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
    QElapsedTimer still;
    still.start();

    // The first paint that comes is shown.
    REQUIRE(settle([&] { return page.painted(); }));
    CHECK(ScorePage::paintCount() == paints + 1);

    // Once the size has been still for longer than the page waits, nothing is
    // left on its way: the events are run past that wait before looking. A
    // first paint slower than the wait is overtaken by the one at the settled
    // size, so one paint or two are shown, never one per frame.
    bool quiet = false;
    while (!quiet && still.elapsed() < 5000) {
        const bool waited = still.elapsed() > 300;
        QCoreApplication::processEvents();
        quiet = waited && ScorePage::paintingCount() == 0;
    }
    REQUIRE(quiet);
    CHECK(ScorePage::paintCount() - paints <= 2);

    // The texture shown is the one for the settled size: painting the page
    // again keeps it.
    const int kept = ScorePage::keptCount();
    emit document.layoutChanged();
    CHECK(ScorePage::keptCount() == kept + 1);
    CHECK(ScorePage::paintingCount() == 0);
}
