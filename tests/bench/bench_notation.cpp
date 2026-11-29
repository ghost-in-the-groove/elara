// SPDX-License-Identifier: AGPL-3.0-or-later
// Benchmarks for elara_notation: laying out staves and writing them as SVG.
#include <elara/core/commands.hpp>
#include <elara/core/entry.hpp>
#include <elara/core/measure_layout.hpp>
#include <elara/core/song.hpp>
#include <elara/core/validation.hpp>
#include <elara/io/compression.hpp>
#include <elara/notation/caret.hpp>
#include <elara/notation/font_outlines.hpp>
#include <elara/notation/layout_issues.hpp>
#include <elara/notation/page_layout.hpp>
#include <elara/notation/pdf.hpp>
#include <elara/notation/smufl.hpp>
#include <elara/notation/staff_layout.hpp>
#include <elara/notation/svg.hpp>

#include "bench_songs.hpp"
#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

using elara::notation::EngravingFont;
using elara::notation::layoutPages;
using elara::notation::layoutStaff;
using elara::notation::layoutSystem;
using elara::notation::StaffSelection;
using elara::notation::StaffView;

namespace {

const EngravingFont& bravura() {
    static const EngravingFont font = [] {
        auto loaded =
            EngravingFont::fromMetadataFile(std::filesystem::path(ELARA_FONT_DIR) / "Bravura.json");
        REQUIRE(loaded.has_value());
        return *std::move(loaded);
    }();
    return font;
}

// The bytes a display list holds: its vectors by capacity, with what their
// items hold (onsets, text beyond the small-string buffer, polygon points).
template <class T>
std::size_t heldBytes(const std::vector<T>& items) {
    return items.capacity() * sizeof(T);
}

std::size_t geometryBytes(const elara::notation::DisplayList& list) {
    std::size_t bytes = sizeof(list) + heldBytes(list.systems) + heldBytes(list.staves) +
                        heldBytes(list.measures) + heldBytes(list.columns) +
                        heldBytes(list.glyphs) + heldBytes(list.lines) + heldBytes(list.beams) +
                        heldBytes(list.texts) + heldBytes(list.curves) + heldBytes(list.polygons);
    for (const auto& measure : list.measures) {
        bytes += heldBytes(measure.onsets);
    }
    const std::size_t small = std::string().capacity();
    for (const auto& text : list.texts) {
        bytes += text.text.capacity() > small ? text.text.capacity() + 1 : 0;
    }
    for (const auto& polygon : list.polygons) {
        bytes += heldBytes(polygon.points);
    }
    return bytes;
}

std::size_t geometryBytes(const std::vector<elara::notation::DisplayList>& pages) {
    std::size_t bytes = 0;
    for (const auto& page : pages) {
        bytes += geometryBytes(page);
    }
    return bytes;
}

} // namespace

TEST_CASE("Notation benchmarks", "[benchmark][notation]") {
    const auto song = elara::bench::largeSong();
    const EngravingFont& font = bravura();
    const auto list = layoutStaff(song, 0, 0, font);
    std::printf("one staff of the large song: %zu glyphs, %zu lines, %zu beams, %.0f staff "
                "spaces wide\n",
                list.glyphs.size(), list.lines.size(), list.beams.size(), list.width);

    BENCHMARK("load the Bravura metadata") {
        return EngravingFont::fromMetadataFile(std::filesystem::path(ELARA_FONT_DIR) /
                                               "Bravura.json");
    };
    BENCHMARK("lay out one 500-measure staff (4000 two-note chords)") {
        return layoutStaff(song, 0, 0, font);
    };
    BENCHMARK("lay out 8 measures of that staff (a screenful)") {
        return layoutStaff(song, 0, 0, font, {.firstMeasure = 100, .measureCount = 8});
    };
    BENCHMARK("lay out all 20 staves of the large song") {
        std::size_t items = 0;
        for (std::size_t t = 0; t < song.trackCount(); ++t) {
            items += layoutStaff(song, t, 0, font).glyphs.size();
        }
        return items;
    };
    BENCHMARK("write the 500-measure staff as SVG") {
        return elara::notation::toSvg(list);
    };

    const std::array<StaffSelection, 2> both{StaffSelection{.view = StaffView::Standard},
                                             StaffSelection{.view = StaffView::Tablature}};
    const auto system = layoutSystem(song, both, font);
    std::printf("notation and tablature of one track: %zu glyphs, %zu lines, %zu texts\n",
                system.glyphs.size(), system.lines.size(), system.texts.size());
    BENCHMARK("lay out the tablature of one 500-measure staff") {
        const StaffSelection tab{.view = StaffView::Tablature};
        return layoutSystem(song, std::span(&tab, 1), font);
    };
    BENCHMARK("lay out notation and tablature of one 500-measure staff") {
        return layoutSystem(song, both, font);
    };
    BENCHMARK("lay out notation and tablature of 8 measures") {
        return layoutSystem(song, both, font, {.firstMeasure = 100, .measureCount = 8});
    };
    BENCHMARK("write notation and tablature of the staff as SVG") {
        return elara::notation::toSvg(system);
    };

    // Pages (ADR-0014): line breaking and justification on top of the layout.
    elara::notation::PageLayoutOptions pages;
    const auto paged = layoutPages(song, both, font, pages);
    std::size_t systems = 0;
    for (const auto& page : paged) {
        systems += page.systems.size();
    }
    std::printf("notation and tablature on A4: %zu systems on %zu pages, %.1f MB of geometry\n",
                systems, paged.size(), static_cast<double>(geometryBytes(paged)) / 1e6);
    BENCHMARK("lay out notation and tablature of one track on A4 pages") {
        return layoutPages(song, both, font, pages);
    };
    pages.threads = 1;
    BENCHMARK("the same on one thread") {
        return layoutPages(song, both, font, pages);
    };

    // Two voices on one staff (ADR-0151): a second voice a whole step under the
    // first on every beat, so that every column moves a chord aside.
    const StaffSelection standard{.view = StaffView::Standard};
    elara::core::Song voices = song;
    for (std::size_t m = 0; m < voices.measureCount(); ++m) {
        auto& measure = voices.track(0).staff(0).measure(m);
        measure.voices[1].beats = measure.voices[0].beats;
        for (auto& beat : measure.voices[1].beats) {
            for (auto& note : beat.notes) {
                note.pitch = elara::core::Pitch::fromMidi(note.pitch.midiNumber() - 2);
                note.position.reset();
            }
        }
    }
    BENCHMARK("lay out the notation of one track on A4 pages, on one thread") {
        return layoutPages(song, std::span(&standard, 1), font, pages);
    };
    BENCHMARK("the same with a second voice a step under the first") {
        return layoutPages(voices, std::span(&standard, 1), font, pages);
    };

    // Sound changes (ADR-0208): one at the start of every measure, each named
    // above the staff, is the worst case for finding a measure's changes.
    elara::core::Song sounds = song;
    {
        std::vector<elara::core::MixChange> changes;
        changes.reserve(sounds.measureCount());
        for (std::size_t m = 0; m < sounds.measureCount(); ++m) {
            changes.push_back({.measure = m,
                               .parameter = elara::core::MixParameter::Program,
                               .value = static_cast<double>(24 + (m % 8))});
        }
        sounds.setMixChanges(0, std::move(changes));
    }
    BENCHMARK("the same, a sound change in every measure") {
        return layoutPages(sounds, std::span(&standard, 1), font, pages);
    };

    // Tempo context: a tempo change at the start of every measure, every other
    // one gradual, is the worst case for looking up the tempo in force before a
    // system and the end of each ramp.
    elara::core::Song changing = song;
    for (std::size_t m = 0; m < changing.measureCount(); ++m) {
        changing.measureHeader(m).tempoChanges.push_back(
            {.tempo = elara::core::Tempo(100.0 + static_cast<double>(m % 40)),
             .gradual = m % 2 == 0});
    }
    pages.threads = 0;
    BENCHMARK("the same, a tempo change in every measure") {
        return layoutPages(changing, both, font, pages);
    };

    // Keyboard entry (ADR-0032): the app looks for the caret on every page
    // after each move; the last measure is the worst case. Then a click.
    const elara::core::Caret last{.measure = song.measureCount() - 1, .string = 3};
    BENCHMARK("find the caret on the pages of one track (last measure)") {
        for (const auto& page : paged) {
            if (auto box = elara::notation::caretBox(page, song, last, font)) {
                return box;
            }
        }
        return std::optional<elara::notation::Rect>{};
    };
    const auto& lastPage = paged.back();
    const auto box = elara::notation::caretBox(lastPage, song, last, font);
    REQUIRE(box.has_value());
    const elara::notation::Point centre{box->x + box->width / 2, box->y + box->height / 2};
    BENCHMARK("pick the caret a click on a page points at") {
        return elara::notation::caretAt(lastPage, song, centre, elara::core::Caret{}, font);
    };
    std::vector<StaffSelection> score;
    for (std::size_t t = 0; t < song.trackCount(); ++t) {
        score.push_back({.track = t});
    }
    {
        const auto all = layoutPages(song, score, font, pages);
        std::printf("all 20 staves on A4: %zu pages, %.1f MB of geometry\n", all.size(),
                    static_cast<double>(geometryBytes(all)) / 1e6);
        // Layout issues (ADR-0150): a sweep over every page; divide by the
        // pages for the cost of one.
        std::printf("layout issues of those pages: %zu\n",
                    elara::notation::layoutIssues(all, font, pages).size());
        BENCHMARK("find the layout issues of all 20 staves on A4 pages") {
            return elara::notation::layoutIssues(all, font, pages);
        };
        // What the app pays to keep the issues of the pages an edit left as
        // they were: each page compared with itself laid out again, equal to
        // the last item.
        const auto again = layoutPages(song, score, font, pages);
        BENCHMARK("tell which of all 20 staves' A4 pages a layout left as they were") {
            std::size_t same = 0;
            for (std::size_t p = 0; p < all.size() && p < again.size(); ++p) {
                if (all[p] == again[p]) {
                    ++same;
                }
            }
            return same;
        };

        // The gaps of short voices (ADR-0021), which the app marks over each
        // page it shows after a layout: the worst case, every voice of every
        // track a beat short, so that each of a page's measures has one per
        // staff and the issues of the whole song are passed over.
        elara::core::Song gappy = song;
        for (std::size_t t = 0; t < gappy.trackCount(); ++t) {
            for (std::size_t m = 0; m < gappy.measureCount(); ++m) {
                auto& beats = gappy.track(t).staff(0).measure(m).voices[0].beats;
                if (beats.size() > 1) {
                    beats.pop_back();
                }
            }
        }
        std::vector<std::size_t> tracks(gappy.trackCount());
        for (std::size_t t = 0; t < tracks.size(); ++t) {
            tracks[t] = t;
        }
        const auto issues = elara::core::voiceLengthIssues(gappy, tracks);
        const auto gappyPages = layoutPages(gappy, score, font, pages);
        std::printf("short voices of all 20 staves: %zu, on the first A4 page: %zu\n",
                    issues.size(),
                    elara::notation::gapMarks(gappyPages.front(), gappy, issues, font).size());
        BENCHMARK("mark the gaps of a page of all 20 staves, every voice short") {
            return elara::notation::gapMarks(gappyPages.front(), gappy, issues, font);
        };
    }
    pages.threads = 0;
    BENCHMARK("lay out all 20 staves of the large song on A4 pages") {
        return layoutPages(song, score, font, pages);
    };
    pages.threads = 1;
    BENCHMARK("the same on one thread ") {
        return layoutPages(song, score, font, pages);
    };

    // Incremental relayout (ADR-0052): each call lays out the other of two
    // versions of the song a note apart (measure 250 of the first track), as
    // the app does after an edit and its undo.
    pages.threads = 0;
    auto before = std::make_shared<const elara::core::Song>(song);
    elara::core::Song changed = song;
    auto& note = changed.track(0).staff(0).measure(250).voices[0].beats[0].notes.front();
    note.pitch = elara::core::Pitch::fromMidi(note.pitch.midiNumber() + 1);
    auto after = std::make_shared<const elara::core::Song>(std::move(changed));
    const auto relayout = [&](std::span<const StaffSelection> staves, const char* what) {
        elara::notation::PageLayoutCache cache;
        bool flip = false;
        (void)cache.layout(before, staves, font, pages);
        BENCHMARK(what) {
            flip = !flip;
            return cache.layout(flip ? after : before, staves, font, pages);
        };
        const auto reuse = cache.lastReuse();
        std::printf("%s: %zu of %zu measures measured, %zu of %zu systems laid out\n", what,
                    reuse.measured, reuse.measures, reuse.laidOut, reuse.systems);
    };
    relayout(both, "lay out one track on A4 pages again after an edit");
    relayout(score, "lay out all 20 staves on A4 pages again after an edit");

    // Layout settings (ADR-0153): each call lays out with the other of two
    // densities, which starts the cache again, as a change of settings does.
    elara::notation::PageLayoutOptions looser = pages;
    looser.density = 1.2;
    const auto resettle = [&](std::span<const StaffSelection> staves, const char* what) {
        elara::notation::PageLayoutCache cache;
        bool flip = false;
        (void)cache.layout(before, staves, font, pages);
        BENCHMARK(what) {
            flip = !flip;
            return cache.layout(before, staves, font, flip ? looser : pages);
        };
    };
    resettle(both, "lay out one track on A4 pages again after a change of layout settings");
    resettle(score, "lay out all 20 staves on A4 pages again after a change of layout settings");

    // Room (ADR-0152): the song with room before every beat laid out whole,
    // then again after the room of one beat (measure 250 of the first track)
    // changes, as after an edit.
    const elara::core::Song roomy = elara::bench::withRoomEverywhere(song);
    BENCHMARK("lay out notation and tablature of one track on A4 pages, room before every beat") {
        return layoutPages(roomy, both, font, pages);
    };
    BENCHMARK("lay out all 20 staves on A4 pages, room before every beat") {
        return layoutPages(roomy, score, font, pages);
    };
    elara::core::Song moved = song;
    moved.track(0).staff(0).measure(250).voices[0].beats[3].room = 6;
    after = std::make_shared<const elara::core::Song>(std::move(moved));
    relayout(both, "lay out one track on A4 pages again after a change of room");
    relayout(score, "lay out all 20 staves on A4 pages again after a change of room");

    // A step of a grip's drag (ADR-0152), as the app shows it before the
    // grip is let go: a copy of the song, which shares every measure but the
    // one the command replaces, a quarter staff space more room before one
    // column of measure 250, and the copy laid out by the cache that laid out
    // the step before.
    {
        elara::notation::PageLayoutCache cache;
        (void)cache.layout(before, both, font, pages);
        const elara::core::Caret caret{.measure = 250, .beat = 3};
        const std::array tracks{std::size_t{0}};
        int quarters = 0;
        BENCHMARK("show a step of a drag of a grip on one track's A4 pages") {
            quarters = quarters % 40 + 1; // never the room it has, 0
            auto copy = std::make_shared<elara::core::Song>(song);
            elara::core::setColumnRoom(song, caret, tracks, quarters).command->apply(*copy);
            return cache.layout(std::move(copy), both, font, pages);
        };
    }

    // Stored breaks (ADR-0152) in the first track's measure layouts, which
    // its staves read when shown alone: a system break every 10 measures
    // splits the line breaking; a keep on every measure is the most the line
    // breaker weighs.
    const auto everyMeasure = [&](auto kindAt) {
        elara::core::Song broken = song;
        std::vector<elara::core::MeasureLayout> layouts(song.measureCount());
        for (std::size_t m = 0; m < layouts.size(); ++m) {
            layouts[m].breakBefore = kindAt(m);
        }
        broken.setMeasureLayouts(elara::core::LayoutScope::ofTrack(0),
                                 elara::core::MeasureLayouts(std::move(layouts)));
        return broken;
    };
    const elara::core::Song tenths = everyMeasure([](std::size_t m) {
        return m % 10 == 0 ? elara::core::Break::System : elara::core::Break::Auto;
    });
    const elara::core::Song kept =
        everyMeasure([](std::size_t) { return elara::core::Break::Keep; });
    BENCHMARK("lay out one track on A4 pages, a system break every 10 measures") {
        return layoutPages(tenths, both, font, pages);
    };
    BENCHMARK("lay out one track on A4 pages, every measure kept with the one before") {
        return layoutPages(kept, both, font, pages);
    };
    after = std::make_shared<const elara::core::Song>(tenths);
    relayout(both, "lay out one track on A4 pages again after a change of breaks");

    // A measure's spacing (ADR-0152) in the first track's measure layouts:
    // every measure spaced otherwise laid out whole, then again after the
    // spacing of one measure (measure 250) changes, as after an edit.
    elara::core::Song spaced = song;
    std::vector<elara::core::MeasureLayout> spacings(song.measureCount());
    for (std::size_t m = 0; m < spacings.size(); ++m) {
        spacings[m].spacing = m % 2 == 0 ? 120 : 90;
    }
    spaced.setMeasureLayouts(elara::core::LayoutScope::ofTrack(0),
                             elara::core::MeasureLayouts(std::move(spacings)));
    BENCHMARK("lay out one track on A4 pages, every measure spaced otherwise") {
        return layoutPages(spaced, both, font, pages);
    };
    elara::core::Song respaced = song;
    const std::pair<std::size_t, std::uint8_t> looserOne{250, 150};
    elara::core::changeMeasureSpacing(song, elara::core::LayoutScope::ofTrack(0),
                                      std::span(&looserOne, 1))
        ->apply(respaced);
    after = std::make_shared<const elara::core::Song>(std::move(respaced));
    relayout(both, "lay out one track on A4 pages again after a change of spacing");

    // Locking the breaks of every system reads the system boxes of pages
    // already laid out and makes one command; it lays nothing out itself.
    const auto shown = layoutPages(song, both, font, pages);
    BENCHMARK("lock the breaks of every measure of one track's A4 pages") {
        return elara::core::changeBreaks(
            song, elara::core::LayoutScope::ofTrack(0),
            elara::notation::lockedBreaks(shown, 0, song.measureCount()), "Lock system breaks");
    };
}

// PDF (ADR-0074): the font's outlines read once, then the A4 pages of one
// track (notation and tablature) written plain and compressed, as the app and
// the CLI write them, on every core and on one thread.
TEST_CASE("PDF benchmarks", "[benchmark][notation][pdf]") {
    const auto song = elara::bench::largeSong();
    const std::array<StaffSelection, 2> both{StaffSelection{.view = StaffView::Standard},
                                             StaffSelection{.view = StaffView::Tablature}};
    const auto paged = layoutPages(song, both, bravura(), {});
    const auto otf = std::filesystem::path(ELARA_FONT_DIR) / "Bravura.otf";
    BENCHMARK("read the outlines of the glyphs from Bravura.otf") {
        return elara::notation::FontOutlines::fromFile(otf);
    };
    const auto outlines = elara::notation::FontOutlines::fromFile(otf);
    REQUIRE(outlines.has_value());
    elara::notation::PdfOptions compressed{.compress = elara::io::zlibCompress};
    std::printf("%zu A4 pages as PDF: %zu bytes, %zu compressed\n", paged.size(),
                elara::notation::toPdf(paged, *outlines).size(),
                elara::notation::toPdf(paged, *outlines, compressed).size());
    BENCHMARK("write those pages as PDF") {
        return elara::notation::toPdf(paged, *outlines);
    };
    BENCHMARK("write those pages as PDF, compressed") {
        return elara::notation::toPdf(paged, *outlines, compressed);
    };
    compressed.threads = 1;
    BENCHMARK("the same on one thread") {
        return elara::notation::toPdf(paged, *outlines, compressed);
    };
    BENCHMARK("write those pages as PDF, on one thread") {
        return elara::notation::toPdf(paged, *outlines, {.threads = 1});
    };
}
