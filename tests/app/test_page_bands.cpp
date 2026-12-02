// SPDX-License-Identifier: AGPL-3.0-or-later
// A page is painted in bands, one a system (ADR-0248): painted in their places
// they show the page, and a band that only moved keeps the list it had.
#include <ghostnote/core/song.hpp>
#include <ghostnote/notation/display_list.hpp>
#include <ghostnote/notation/page_layout.hpp>
#include <ghostnote/notation/smufl.hpp>
#include <ghostnote/notation/staff_layout.hpp>

#include "../bench/bench_songs.hpp"
#include "page_bands.hpp"
#include "score_painter.hpp"
#include <QColor>
#include <QImage>
#include <QPainter>
#include <QPoint>
#include <QRect>
#include <QString>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <sstream>
#include <utility>
#include <vector>

using ghostnote::app::PageBand;
using ghostnote::app::pageBands;
using ghostnote::notation::CurveItem;
using ghostnote::notation::DisplayList;
using ghostnote::notation::LineItem;
using ghostnote::notation::Role;
using ghostnote::notation::SystemBox;
using ghostnote::notation::TextItem;

namespace {

const std::filesystem::path kFonts = GHOSTNOTE_FONT_DIR;

const ghostnote::app::ScorePainter& painter() {
    static const ghostnote::app::ScorePainter bravura(ghostnote::app::ScoreFonts::fromDirectory(
        QString::fromStdU16String(kFonts.generic_u16string())));
    return bravura;
}

const ghostnote::notation::EngravingFont& metrics() {
    static const ghostnote::notation::EngravingFont font = [] {
        auto loaded = ghostnote::notation::EngravingFont::fromMetadataFile(kFonts / "Bravura.json");
        REQUIRE(loaded.has_value());
        return *std::move(loaded);
    }();
    return font;
}

// The pages of one guitar track, notation over tablature, with a title.
std::vector<DisplayList> guitarPages() {
    ghostnote::core::Song song = ghostnote::bench::largeSong(1, 40);
    song.info().title = "Bands";
    song.info().artist = "The Painters";
    const std::array<std::size_t, 1> track{0};
    const auto staves =
        ghostnote::notation::selectTracks(song, track, ghostnote::notation::TrackView::Both);
    return ghostnote::notation::layoutPages(
        song, staves, metrics(), ghostnote::notation::pageOptions(ghostnote::notation::kA4));
}

// Five staff lines from y = `top`, as layout draws them.
void staff(DisplayList& page, double top) {
    for (int line = 0; line < 5; ++line) {
        page.lines.push_back(LineItem{.from = {5.0, top + line},
                                      .to = {95.0, top + line},
                                      .thickness = 0.13,
                                      .role = Role::StaffLine});
    }
}

// A page 100 staff spaces square with a staff in each of two systems, at
// `first` and `second`, and its number at the foot.
DisplayList twoSystems(double first, double second) {
    DisplayList page;
    page.width = 100.0;
    page.top = 0.0;
    page.bottom = 100.0;
    for (const double y : {first, second}) {
        page.systems.push_back(SystemBox{.measureCount = 1,
                                         .x = 5.0,
                                         .y = y,
                                         .width = 90.0,
                                         .height = 4.0,
                                         .top = y - 2.0,
                                         .bottom = y + 6.0});
        staff(page, y);
    }
    page.texts.push_back(TextItem{.text = "2", .origin = {50.0, 95.0}, .role = Role::Credit});
    return page;
}

// The band holding the ink from `top` to `bottom` on its page; fails unless
// exactly one does.
const PageBand& bandOf(const std::vector<PageBand>& bands, double top, double bottom) {
    const auto holds = [&](const PageBand& band) {
        return band.top <= top && band.bottom >= bottom;
    };
    REQUIRE(std::ranges::count_if(bands, holds) == 1);
    return *std::ranges::find_if(bands, holds);
}

// `bands` painted each in its place on the page, clipped to its own rows of
// pixels, at `scale` pixels per staff space.
QImage painted(const DisplayList& page, const std::vector<PageBand>& bands, double scale) {
    QImage image(static_cast<int>(std::ceil(page.width * scale)),
                 static_cast<int>(std::ceil((page.bottom - page.top) * scale)),
                 QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::white);
    QPainter canvas(&image);
    for (const PageBand& band : bands) {
        const int from = static_cast<int>(std::floor((band.top - page.top) * scale));
        const int to = static_cast<int>(std::floor((band.bottom - page.top) * scale));
        canvas.save();
        canvas.setClipRect(QRect(0, from, image.width(), to - from));
        canvas.translate(0.0, (band.top - page.top) * scale);
        painter().paint(canvas, *band.list, scale);
        canvas.restore();
    }
    return image;
}

// Where `a` and `b` differ by more than the rasteriser's rounding (it places
// edges to a fraction of a pixel, so the same item drawn from another origin
// can differ by a few levels): how many pixels, the first, top to bottom, and
// the largest difference anywhere. An item missing from a band differs by far
// more.
constexpr int kRounding = 16;

struct Differences {
    int count = 0;
    QPoint first{-1, -1};
    int most = 0;
};

Differences differences(const QImage& a, const QImage& b) {
    REQUIRE(a.size() == b.size());
    Differences found;
    for (int y = 0; y < a.height(); ++y) {
        for (int x = 0; x < a.width(); ++x) {
            const QRgb p = a.pixel(x, y);
            const QRgb q = b.pixel(x, y);
            const int by = std::max({std::abs(qRed(p) - qRed(q)), std::abs(qGreen(p) - qGreen(q)),
                                     std::abs(qBlue(p) - qBlue(q))});
            found.most = std::max(found.most, by);
            if (by > kRounding) {
                if (found.count++ == 0) {
                    found.first = QPoint(x, y);
                }
            }
        }
    }
    return found;
}

} // namespace

TEST_CASE("page bands: one band a system, the credits above it and the page number below",
          "[app]") {
    const std::vector<DisplayList> pages = guitarPages();
    REQUIRE(pages.size() >= 2);
    for (std::size_t p = 0; p < 2; ++p) {
        const DisplayList& page = pages[p];
        REQUIRE(page.systems.size() >= 2);
        const std::vector<PageBand> bands = pageBands(page, metrics());
        INFO("page " << p + 1);
        // The systems, and the credits or the number.
        CHECK(bands.size() == page.systems.size() + 1);
        for (const SystemBox& system : page.systems) {
            (void)bandOf(bands, system.top, system.bottom);
        }
        for (std::size_t b = 0; b < bands.size(); ++b) {
            const PageBand& band = bands[b];
            CHECK(band.top >= page.top);
            CHECK(band.bottom <= page.bottom);
            CHECK(band.top < band.bottom);
            if (b > 0) {
                CHECK(bands[b - 1].bottom <= band.top);
            }
            // A list of its own, from 0 to its height, as wide as the page.
            REQUIRE(band.list != nullptr);
            CHECK(band.list->top == 0.0);
            CHECK(std::abs(band.list->bottom - (band.bottom - band.top)) < 1e-6);
            CHECK(band.list->width == page.width);
        }
        const auto credits = [](const DisplayList& list) {
            return std::ranges::count_if(
                list.texts, [](const TextItem& text) { return text.role == Role::Credit; });
        };
        const auto title = p == 0 ? bands.front() : bands.back();
        CHECK(credits(*title.list) == credits(page));
        CHECK(credits(*title.list) > 0);
    }
}

TEST_CASE("page bands: painted each in its place they show the page", "[app]") {
    const std::vector<DisplayList> pages = guitarPages();
    for (std::size_t p = 0; p < 2; ++p) {
        const DisplayList& page = pages[p];
        const std::vector<PageBand> bands = pageBands(page, metrics());
        // 100 % and 200 % on a screen of 1.5 device pixels per pixel.
        for (const double scale : {6.6 * 1.5, 13.2 * 1.5}) {
            INFO("page " << p + 1 << " at " << scale << " pixels per staff space");
            const QImage whole = painter().render(page, scale);
            const QImage inBands = painted(page, bands, scale);
            const Differences found = differences(whole, inBands);
            INFO("first at (" << found.first.x() << ", " << found.first.y()
                              << "), y = " << page.top + (found.first.y() / scale)
                              << " on the page, by " << found.most << " at most");
            std::ostringstream edges;
            for (const PageBand& band : bands) {
                edges << " [" << band.top << ", " << band.bottom << "]";
            }
            INFO("bands" << edges.str());
            CHECK(found.count == 0);
        }
    }
}

TEST_CASE("page bands: a system moved down keeps the list of its band", "[app]") {
    const DisplayList page = twoSystems(10.0, 40.0);
    DisplayList moved = twoSystems(10.0, 41.37);
    const std::vector<PageBand> before = pageBands(page, metrics());
    const std::vector<PageBand> after = pageBands(moved, metrics());
    // The two systems and the number.
    REQUIRE(before.size() == 3);
    REQUIRE(after.size() == 3);
    const PageBand& second = bandOf(before, 40.0, 44.0);
    const PageBand& secondMoved = bandOf(after, 41.37, 45.37);
    CHECK(std::abs(secondMoved.top - second.top - 1.37) < 1e-9);
    CHECK(*secondMoved.list == *second.list);
    CHECK(*after.front().list == *before.front().list);
    CHECK(*after.back().list == *before.back().list);
    // A system changed: its band is not.
    moved.lines.back().thickness = 0.2;
    CHECK_FALSE(*bandOf(pageBands(moved, metrics()), 41.37, 45.37).list == *second.list);
}

TEST_CASE("page bands: an item reaching from one system to the next is in every band it crosses",
          "[app]") {
    DisplayList page = twoSystems(10.0, 40.0);
    page.curves.push_back(CurveItem{.from = {50.0, 15.0},
                                    .control1 = {52.0, 20.0},
                                    .control2 = {52.0, 34.0},
                                    .to = {50.0, 39.0},
                                    .thickness = 0.2,
                                    .endThickness = 0.2,
                                    .role = Role::Slur});
    const std::vector<PageBand> bands = pageBands(page, metrics());
    // The two systems, what lies between them and the number.
    REQUIRE(bands.size() == 4);
    for (std::size_t b = 0; b < 3; ++b) {
        INFO("band " << b + 1);
        CHECK(bands[b].list->curves.size() == 1);
    }
    CHECK(bands[0].list->lines.size() == 5);
    CHECK(bands[1].list->lines.empty());
    CHECK(bands[2].list->lines.size() == 5);
    CHECK(bands[3].list->curves.empty());
    CHECK(bands[0].bottom == bands[1].top);
    CHECK(bands[1].bottom == bands[2].top);
}

TEST_CASE("page bands: what has no system is one band as tall as its ink, and nothing is none",
          "[app]") {
    DisplayList page;
    page.width = 100.0;
    page.bottom = 100.0;
    CHECK(pageBands(page, metrics()).empty());

    page.texts.push_back(
        TextItem{.text = "Title", .origin = {50.0, 20.0}, .size = 3.0, .role = Role::Credit});
    const std::vector<PageBand> bands = pageBands(page, metrics());
    REQUIRE(bands.size() == 1);
    CHECK(bands.front().top > 10.0);
    CHECK(bands.front().top < 17.0);
    CHECK(bands.front().bottom > 20.0);
    CHECK(bands.front().bottom < 23.0);
    CHECK(bands.front().list->texts.size() == 1);
    CHECK(bands.front().list->texts.front().origin.y ==
          std::round((20.0 - bands.front().top) * 1e6) / 1e6);
}
