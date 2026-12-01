// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/core/validation.hpp>
#include <ghostnote/io/native_format.hpp>
#include <ghostnote/io/text_tab.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace core = ghostnote::core;
using ghostnote::io::ImportResult;
using ghostnote::io::importTextTab;
using ghostnote::io::importTextTabFile;

namespace {

std::filesystem::path corpusDir() {
    return std::filesystem::path(GHOSTNOTE_CORPUS_DIR) / "text";
}

ImportResult parse(std::string_view text) {
    auto result = importTextTab(text);
    if (!result) {
        FAIL(result.error().message);
    }
    return std::move(*result);
}

// "4=6/3+5/5 8=r": each beat's duration, then string/fret of its notes.
std::string summary(const core::Voice& voice) {
    std::string text;
    for (const core::Beat& beat : voice.beats) {
        if (!text.empty()) {
            text += ' ';
        }
        text += beat.duration.toString() + '=';
        if (beat.notes.empty()) {
            text += 'r';
        }
        for (std::size_t i = 0; i < beat.notes.size(); ++i) {
            const auto& position = beat.notes[i].position;
            text += (i > 0 ? "+" : "") + std::to_string(position ? position->string : 0) + '/' +
                    std::to_string(position ? position->fret : -1);
        }
    }
    return text;
}

std::string measureOf(const ImportResult& result, std::size_t measure, std::size_t track = 0) {
    return summary(result.song.track(track).staff(0).measure(measure).voices.front());
}

const core::Note& noteAt(const ImportResult& result, std::size_t measure, std::size_t beat,
                         std::size_t note = 0) {
    return result.song.track(0).staff(0).measure(measure).voices.front().beats.at(beat).notes.at(
        note);
}

bool warned(const ImportResult& result, std::string_view text) {
    return std::ranges::any_of(result.warnings, [text](const std::string& warning) {
        return warning.find(text) != std::string::npos;
    });
}

std::string readText(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

} // namespace

TEST_CASE("Text tab: a staff among prose, its tuning, frets and spacing", "[io][texttab]") {
    const ImportResult result = parse("Title: Corpus Riff\n"
                                      "Artist: Ghost in the Groove\n"
                                      "\n"
                                      "Play it slowly.\n"
                                      "\n"
                                      "e|-----------------|-----------------|\n"
                                      "B|-----------------|-----------------|\n"
                                      "G|-----------------|-----------------|\n"
                                      "D|--5---7---5---7--|-5-5-5-5-5-5-5-5-|\n"
                                      "A|--3---5---3---5--|-----------------|\n"
                                      "E|-----------------|-----------------|\n"
                                      "\n"
                                      "Then again.\n");
    const core::Song& song = result.song;
    CHECK(song.info().title == "Corpus Riff");
    CHECK(song.info().artist == "Ghost in the Groove");
    REQUIRE(song.trackCount() == 1);
    REQUIRE(song.measureCount() == 2);
    CHECK(song.track(0).staff(0).tuning() == core::Tuning::standardGuitar());
    CHECK(measureOf(result, 0) == "4=4/5+5/3 4=4/7+5/5 4=4/5+5/3 4=4/7+5/5");
    CHECK(measureOf(result, 1) == "8=4/5 8=4/5 8=4/5 8=4/5 8=4/5 8=4/5 8=4/5 8=4/5");
    CHECK(noteAt(result, 0, 0).pitch == core::Pitch(core::Step::G, 0, 3));
    CHECK(core::validate(song).empty());
    // The rhythm and the meter are guesses, and say so; the tuning is written.
    CHECK(warned(result, "no time signature written: 4/4 assumed"));
    CHECK(warned(result, "Electric Guitar: rhythm guessed from the spacing (2 times, first in "
                         "measure 1)"));
    CHECK_FALSE(warned(result, "tuning"));
}

TEST_CASE("Text tab: rests, short measures and the last note's length", "[io][texttab]") {
    const ImportResult result = parse("3/4\n"
                                      "|-----------|---------5---|--5---7-8---|\n"
                                      "|-----------|-------------|------------|\n"
                                      "|-----------|-------------|------------|\n"
                                      "|-----------|-------------|------------|\n");
    CHECK(result.song.measureHeader(0).timeSignature == core::TimeSignature(3, 4));
    CHECK(measureOf(result, 0).empty()); // a measure rest
    CHECK(measureOf(result, 1) == "2=r 4=1/5");
    CHECK(measureOf(result, 2) == "4=1/5 8=1/7 4.=1/8");
    CHECK_FALSE(warned(result, "time signature"));
    // Four lines without letters are a bass in standard tuning, said.
    CHECK(result.song.track(0).staff(0).tuning() == core::Tuning::standardBass());
    CHECK(warned(result, "Electric Bass: no tuning written: standard tuning assumed"));
}

TEST_CASE("Text tab: tunings from the letters, a tuning line and a capo", "[io][texttab]") {
    SECTION("the letters at the start of the lines, with flats") {
        const ImportResult result = parse("Eb|--0--|\nBb|--0--|\nGb|--0--|\n"
                                          "Db|--0--|\nAb|--0--|\nEb|--0--|\n");
        CHECK(result.song.track(0).staff(0).tuning() ==
              core::Tuning::preset("guitar-half-step-down"));
        CHECK(noteAt(result, 0, 0).pitch.alter() == -1);
    }
    SECTION("drop D from the letters") {
        const ImportResult result = parse("E|--0--|\nB|--0--|\nG|--0--|\n"
                                          "D|--0--|\nA|--0--|\nD|--0--|\n");
        CHECK(result.song.track(0).staff(0).tuning() == core::Tuning::preset("guitar-drop-d"));
    }
    SECTION("a tuning and a capo written above") {
        const ImportResult result = parse("Tuning: D A D G A D\nCapo: 2nd fret\n\n"
                                          "|--2--|\n|--3--|\n|--2--|\n|--0--|\n|--0--|\n|--0--|\n");
        const core::Staff& staff = result.song.track(0).staff(0);
        CHECK(staff.tuning() == core::Tuning::preset("guitar-dadgad"));
        CHECK(staff.capo() == 2);
        CHECK(noteAt(result, 0, 0).pitch.midiNumber() == 62 + 2 + 2); // D4, fret 2 over a capo
        CHECK_FALSE(warned(result, "tuning"));
    }
    SECTION("several facts on one line") {
        const ImportResult result = parse("Standard tuning, capo III, 96 bpm\n"
                                          "|--2--|\n|--3--|\n|--2--|\n|--0--|\n|--0--|\n|--0--|\n");
        CHECK(result.song.track(0).staff(0).capo() == 3);
        CHECK(result.song.startTempo().bpm() == 96.0);
        CHECK_FALSE(warned(result, "tuning"));
    }
}

TEST_CASE("Text tab: techniques as text tabs write them", "[io][texttab]") {
    const ImportResult result =
        parse("e|--5h7p5--7b9--7b9r7--|--5/7--7\\5--3s5--5~~--|----------------------|"
              "----------------------|\n"
              "B|---------------------|----------------------|----------------------|"
              "----------------------|\n"
              "G|---------------------|----------------------|----------------------|"
              "----------------------|\n"
              "D|---------------------|----------------------|--x---<12>--[7]--(5)--|"
              "----------------------|\n"
              "A|---------------------|----------------------|----------------------|"
              "----------------------|\n"
              "E|---------------------|----------------------|----------------------|"
              "--t12p5---/7---7\\-----|\n");
    REQUIRE(result.song.measureCount() == 4);
    // The beats of a measure that hold notes, and their first notes.
    const auto notes = [&result](std::size_t measure) {
        std::vector<std::pair<const core::Beat*, const core::Note*>> found;
        for (const core::Beat& beat :
             result.song.track(0).staff(0).measure(measure).voices.front().beats) {
            if (!beat.notes.empty()) {
                found.emplace_back(&beat, &beat.notes.front());
            }
        }
        return found;
    };
    const auto first = notes(0);
    REQUIRE(first.size() == 5);
    CHECK_FALSE(first[0].second->effects.legatoFromPrevious);
    CHECK(first[1].second->effects.legatoFromPrevious); // h
    CHECK(first[2].second->effects.legatoFromPrevious); // p
    CHECK(core::bendForm(first[3].second->effects.bend) == core::BendForm::Bend);
    CHECK(first[3].second->effects.bend.maxCents() == 200);
    CHECK(core::bendForm(first[4].second->effects.bend) == core::BendForm::BendRelease);
    CHECK(first[4].second->position->fret == 7);

    const auto slides = notes(1);
    REQUIRE(slides.size() == 7);
    CHECK(slides[0].second->effects.slideOut == core::SlideOut::Legato); // 5/7
    CHECK(slides[2].second->effects.slideOut == core::SlideOut::Legato); // 7\5
    CHECK(slides[4].second->effects.slideOut == core::SlideOut::Legato); // 3s5
    CHECK(slides[6].second->effects.vibrato == core::Vibrato::Slight);   // 5~~

    const auto marks = notes(2);
    REQUIRE(marks.size() == 4);
    CHECK(marks[0].second->effects.deadNote); // x
    CHECK(marks[1].second->effects.harmonic ==
          core::Harmonic{.kind = core::HarmonicKind::Natural, .fretTenths = 120});
    CHECK(marks[2].second->effects.harmonic.kind == core::HarmonicKind::Artificial);
    CHECK(marks[3].second->effects.ghost); // (5)

    const auto low = notes(3);
    REQUIRE(low.size() == 4);
    CHECK(low[0].first->effects.bassTechnique == core::BassTechnique::Tap); // t12
    CHECK(low[1].second->effects.legatoFromPrevious);                       // p5
    CHECK(low[2].second->effects.slideIn == core::SlideIn::FromBelow);      // /7
    CHECK(low[3].second->effects.slideOut == core::SlideOut::Downwards);    // 7\ .
    CHECK(core::validate(result.song).empty());
}

TEST_CASE("Text tab: palm mutes and let ring written above the staff", "[io][texttab]") {
    const ImportResult result = parse("  PM-------      let ring\n"
                                      "e|---------------------|\n"
                                      "B|---------------------|\n"
                                      "G|---------------------|\n"
                                      "D|---------------------|\n"
                                      "A|--3---3---3---3---3--|\n"
                                      "E|---------------------|\n");
    CHECK(noteAt(result, 0, 0).effects.palmMute);
    CHECK(noteAt(result, 0, 1).effects.palmMute);
    CHECK_FALSE(noteAt(result, 0, 2).effects.palmMute);
    CHECK(noteAt(result, 0, 4).effects.letRing);
}

TEST_CASE("Text tab: repeats from |* and *| and from x2 after a bar", "[io][texttab]") {
    const ImportResult result = parse("e||*-----|-----*||------|------|  x4\n"
                                      "B||------|------||------|------|\n"
                                      "G||*-----|-----*||------|------|\n"
                                      "D||------|------||------|------|\n"
                                      "A||------|------||------|------|\n"
                                      "E||--0---|--3---||--5---|--7---|\n");
    const core::Song& song = result.song;
    REQUIRE(song.measureCount() == 4);
    CHECK(song.measureHeader(0).repeatStart);
    CHECK(song.measureHeader(1).repeatTimes == 2);
    CHECK(song.measureHeader(3).repeatTimes == 4);
    // The x4 has no start of its own: it repeats from after the repeat before.
    CHECK(song.measureHeader(2).repeatStart);
    CHECK(warned(result, "repeat with no start written"));
    CHECK(song.playOrder() == std::vector<std::size_t>{0, 1, 0, 1, 2, 3, 2, 3, 2, 3, 2, 3});
}

TEST_CASE("Text tab: a rhythm line gives the rhythm", "[io][texttab]") {
    const ImportResult result = parse("Tuning: Drop D\n"
                                      "   Q   E E S S S S Q\n"
                                      "|--0---2-3-5-3-2-0-0---|\n"
                                      "|----------------------|\n"
                                      "|----------------------|\n"
                                      "|----------------------|\n"
                                      "|----------------------|\n"
                                      "|----------------------|\n");
    CHECK(measureOf(result, 0) == "4=1/0 8=1/2 8=1/3 16=1/5 16=1/3 16=1/2 16=1/0 4=1/0");
    CHECK(result.song.track(0).staff(0).tuning() == core::Tuning::preset("guitar-drop-d"));
    CHECK_FALSE(warned(result, "rhythm guessed"));
}

TEST_CASE("Text tab: chord names over the staff become chord symbols", "[io][texttab]") {
    const ImportResult result = parse("   Am      C/G\n"
                                      "e|--0-------0-----|--------|\n"
                                      "B|--1-------1-----|--------|\n"
                                      "G|--2-------0-----|--------|\n"
                                      "D|--2-------2-----|--------|\n"
                                      "A|--0-------3-----|--------|\n"
                                      "E|----------------|--------|\n");
    const auto& beats = result.song.track(0).staff(0).measure(0).voices.front().beats;
    REQUIRE(beats.size() == 2);
    REQUIRE(beats[0].chord);
    CHECK((*beats[0].chord).name == "Am");
    REQUIRE(beats[1].chord);
    CHECK((*beats[1].chord).name == "C/G");
}

TEST_CASE("Text tab: another tuning is another track", "[io][texttab]") {
    const ImportResult result = parse("Guitar:\n"
                                      "e|--0--|--0--|\nB|--0--|--0--|\nG|--0--|--0--|\n"
                                      "D|--0--|--0--|\nA|--0--|--0--|\nE|--0--|--0--|\n"
                                      "\nBass:\n"
                                      "G|--5--|\nD|--5--|\nA|--5--|\nE|--5--|\n");
    REQUIRE(result.song.trackCount() == 2);
    CHECK(result.song.track(1).name() == "Electric Bass");
    CHECK(result.song.track(1).staff(0).tuning() == core::Tuning::standardBass());
    CHECK(measureOf(result, 0, 1) == "1=1/5+2/5+3/5+4/5");
    CHECK(measureOf(result, 1, 1).empty());
    CHECK(warned(result, "Electric Bass: staves with another tuning read as another track"));
}

TEST_CASE("Text tab: text without a staff is an error with a reason", "[io][texttab]") {
    const auto result = importTextTab("Just words.\n--------------\nAnd a line.\n");
    REQUIRE_FALSE(result.has_value());
    CHECK(result.error().message.starts_with("no tablature found"));
    CHECK_FALSE(importTextTabFile(corpusDir() / "no-such-file.txt").has_value());
}

TEST_CASE("Text tab: the corpus files import to valid songs", "[io][texttab]") {
    std::size_t files = 0;
    for (const auto& entry : std::filesystem::directory_iterator(corpusDir())) {
        CAPTURE(entry.path().filename().string());
        const auto result = importTextTabFile(entry.path());
        REQUIRE(result.has_value());
        CHECK(core::validate(result->song).empty());
        ++files;
    }
    CHECK(files >= 3);
}

TEST_CASE("Text tab: damaged text never crashes and imports to loadable songs", "[io][texttab]") {
    std::mt19937 random(20261201);
    constexpr std::string_view kNoise = "-|0123456789hpbrst/\\~xX<>[]()*: \nPMeBGDAE";
    std::uniform_int_distribution<std::size_t> pickNoise(0, kNoise.size() - 1);
    const auto check = [](std::string_view text) {
        const auto result = importTextTab(text);
        if (result) {
            // Whatever was read must be a model the native format accepts.
            REQUIRE(
                ghostnote::io::songFromJson(ghostnote::io::songToJson(result->song)).has_value());
        }
    };
    for (const auto& entry : std::filesystem::directory_iterator(corpusDir())) {
        const std::string text = readText(entry.path());
        CAPTURE(entry.path().filename().string());
        for (std::size_t cut = 0; cut < text.size(); cut += 37) {
            check(std::string_view(text).substr(0, cut));
        }
        std::uniform_int_distribution<std::size_t> where(0, text.size() - 1);
        for (int round = 0; round < 400; ++round) {
            std::string damaged = text;
            for (int n = 0; n < 8; ++n) {
                damaged[where(random)] = kNoise[pickNoise(random)];
            }
            CAPTURE(round);
            check(damaged);
        }
    }
}
