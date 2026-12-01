// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/core/song.hpp>
#include <ghostnote/core/validation.hpp>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

using ghostnote::core::Beat;
using ghostnote::core::Duration;
using ghostnote::core::fillWithRests;
using ghostnote::core::findInstrumentPreset;
using ghostnote::core::Fraction;
using ghostnote::core::Issue;
using ghostnote::core::IssueKind;
using ghostnote::core::Note;
using ghostnote::core::NoteValue;
using ghostnote::core::Pitch;
using ghostnote::core::restsToFill;
using ghostnote::core::Song;
using ghostnote::core::Step;
using ghostnote::core::TimeSignature;
using ghostnote::core::Track;
using ghostnote::core::Tuplet;
using ghostnote::core::validate;
using ghostnote::core::Voice;
using ghostnote::core::VoiceFill;
using ghostnote::core::voiceFill;
using ghostnote::core::voiceGap;

namespace {

Voice voiceOf(std::initializer_list<const char*> durations) {
    Voice voice;
    for (const char* text : durations) {
        const auto duration = Duration::parse(text);
        REQUIRE(duration.has_value());
        voice.beats.push_back(Beat{.duration = *duration, .notes = {Note{}}});
    }
    return voice;
}

// The durations of the rests at the end of `voice`, as text.
std::vector<std::string> restsOf(const Voice& voice) {
    std::vector<std::string> rests;
    for (const auto& beat : voice.beats) {
        if (beat.isRest()) {
            rests.push_back(beat.duration.toString());
        }
    }
    return rests;
}

std::vector<std::string> filled(TimeSignature time, std::initializer_list<const char*> written) {
    Voice voice = voiceOf(written);
    REQUIRE(fillWithRests(voice, time));
    CHECK(voiceFill(voice, time) == VoiceFill::Complete);
    return restsOf(voice);
}

using Texts = std::vector<std::string>;

} // namespace

TEST_CASE("Durations have a compact text form", "[core][validation]") {
    CHECK(Duration(NoteValue::Quarter).toString() == "4");
    CHECK(Duration(NoteValue::Eighth, 1).toString() == "8.");
    CHECK(Duration(NoteValue::Half, 2).toString() == "2..");
    CHECK(Duration(NoteValue::Eighth, 0, Tuplet(3, 2)).toString() == "8*3:2");
    CHECK(Duration(NoteValue::DoubleWhole).toString() == "breve");
    CHECK(Duration(NoteValue::HundredTwentyEighth).toString() == "128");
    CHECK(Duration::parse("16.*5:4") == Duration(NoteValue::Sixteenth, 1, Tuplet(5, 4)));
    CHECK(Duration::parse("breve") == Duration(NoteValue::DoubleWhole));
    CHECK_FALSE(Duration::parse("3").has_value());
    CHECK_FALSE(Duration::parse("4....").has_value());
    CHECK_FALSE(Duration::parse("8*3").has_value());
    CHECK_FALSE(Duration::parse("8*0:2").has_value());
    CHECK_FALSE(Duration::parse("").has_value());
}

TEST_CASE("A voice is empty, incomplete, complete or overfull", "[core][validation]") {
    const TimeSignature common(4, 4);
    CHECK(voiceFill(Voice{}, common) == VoiceFill::Empty);
    CHECK(voiceFill(voiceOf({"4", "4"}), common) == VoiceFill::Incomplete);
    CHECK(voiceFill(voiceOf({"2", "4", "8", "8"}), common) == VoiceFill::Complete);
    CHECK(voiceFill(voiceOf({"1", "8"}), common) == VoiceFill::Overfull);
    CHECK(voiceFill(voiceOf({"4.", "4.", "4"}), TimeSignature(3, 4)) == VoiceFill::Overfull);
}

TEST_CASE("Rests fill a simple meter without hiding its beats", "[core][validation]") {
    CHECK(filled(TimeSignature(4, 4), {"4"}) == Texts{"4", "2"});
    CHECK(filled(TimeSignature(4, 4), {"8"}) == Texts{"8", "4", "2"});
    CHECK(filled(TimeSignature(4, 4), {"4", "8"}) == Texts{"8", "2"});
    CHECK(filled(TimeSignature(3, 4), {"4"}) == Texts{"4", "4"});
    CHECK(filled(TimeSignature(2, 2), {"4"}) == Texts{"4", "2"});
    CHECK(filled(TimeSignature(5, 4), {"4"}) == Texts{"4", "2", "4"});
}

TEST_CASE("Rests fill a compound meter beat by beat", "[core][validation]") {
    CHECK(filled(TimeSignature(6, 8), {"8"}) == Texts{"8", "8", "4."});
    CHECK(filled(TimeSignature(12, 8), {"4."}) == Texts{"4.", "2."});
    CHECK(filled(TimeSignature(9, 8), {"4.", "8"}) == Texts{"8", "8", "4."});
}

TEST_CASE("Rests complete an unfinished tuplet first", "[core][validation]") {
    CHECK(filled(TimeSignature(4, 4), {"8*3:2"}) == Texts{"8*3:2", "8*3:2", "4", "2"});
}

TEST_CASE("Filling leaves empty and overfull voices alone", "[core][validation]") {
    Voice empty;
    CHECK(fillWithRests(empty, TimeSignature(4, 4))); // an empty voice is a measure rest
    CHECK(empty.isEmpty());

    Voice overfull = voiceOf({"1", "4"});
    CHECK_FALSE(fillWithRests(overfull, TimeSignature(4, 4)));
    CHECK(overfull.beats.size() == 2);

    // An eighth of a 5:3 tuplet lasts 3/40; the 7/40 left before the next beat is
    // no sum of 5:3 rests, so nothing is added (not even the rests that fit).
    Voice odd = voiceOf({"8*5:3"});
    CHECK_FALSE(fillWithRests(odd, TimeSignature(4, 4)));
    CHECK(odd.beats.size() == 1);
}

TEST_CASE("A voice says how far it is from its measure and the rests that fill it",
          "[core][validation]") {
    const TimeSignature common(4, 4);
    CHECK(voiceGap(voiceOf({"4", "8"}), common) == Fraction(5, 8));
    CHECK(voiceGap(voiceOf({"1", "8"}), common) == Fraction(-1, 8));
    CHECK(voiceGap(voiceOf({"2", "2"}), common) == Fraction(0));
    CHECK(voiceGap(Voice{}, common) == Fraction(0)); // a measure rest

    const auto texts = [](const std::optional<std::vector<Duration>>& rests) {
        REQUIRE(rests.has_value());
        Texts out;
        for (const Duration& rest : *rests) {
            out.push_back(rest.toString());
        }
        return out;
    };
    // The rests fillWithRests() appends, the voice left as it is.
    const Voice short4 = voiceOf({"4", "8"});
    CHECK(texts(restsToFill(short4, common)) == Texts{"8", "2"});
    CHECK(short4.beats.size() == 2);
    CHECK(texts(restsToFill(voiceOf({"8"}), TimeSignature(6, 8))) == Texts{"8", "8", "4."});
    CHECK(texts(restsToFill(voiceOf({"2", "2"}), common)).empty());
    CHECK(texts(restsToFill(Voice{}, common)).empty());
    // None for a long voice, nor for a gap no such rests write.
    CHECK_FALSE(restsToFill(voiceOf({"1", "4"}), common).has_value());
    CHECK_FALSE(restsToFill(voiceOf({"8*5:3"}), common).has_value());
}

TEST_CASE("Song validation reports where the model is inconsistent", "[core][validation]") {
    Song song;
    song.addTrack(Track::fromPreset(*findInstrumentPreset("electric-guitar")));
    song.appendMeasures(2);
    auto& staff = song.track(0).staff(0);
    CHECK(validate(song).empty());

    // Measure 0: complete, a tie into measure 1 from the same note.
    Beat first{.duration = Duration(NoteValue::Whole), .notes = {staff.frettedNote(6, 3)}};
    staff.measure(0).voices[0].beats.push_back(first);
    Beat tied{.duration = Duration(NoteValue::Half), .notes = {staff.frettedNote(6, 3)}};
    tied.notes[0].effects.tiedFromPrevious = true;
    staff.measure(1).voices[0].beats.push_back(tied);
    CHECK(validate(song) == std::vector<Issue>{{.kind = IssueKind::VoiceIncomplete,
                                                .track = 0,
                                                .staff = 0,
                                                .measure = 1,
                                                .voice = 0}});

    // Measure 1 gets an overfull second voice and broken notes.
    Beat wrong{.duration = Duration(NoteValue::Half), .notes = {staff.frettedNote(5, 2)}};
    wrong.notes[0].pitch = Pitch(Step::C, 0, 4);    // the 5th string at fret 2 is B2
    wrong.notes.push_back(staff.frettedNote(5, 0)); // same string twice
    Beat orphanTie{.duration = Duration(NoteValue::Half), .notes = {staff.frettedNote(1, 0)}};
    orphanTie.notes[0].effects.tiedFromPrevious = true; // previous beat has no E4
    staff.measure(1).voices[0].beats.push_back(wrong);
    auto& second = staff.measure(1).voices[1].beats;
    second.push_back(Beat{.duration = Duration(NoteValue::Whole), .notes = {}});
    second.push_back(orphanTie);

    const auto issues = validate(song);
    const auto has = [&issues](IssueKind kind) {
        return std::ranges::any_of(issues, [kind](const Issue& i) { return i.kind == kind; });
    };
    CHECK(has(IssueKind::VoiceOverfull));
    CHECK(has(IssueKind::FretMismatch));
    CHECK(has(IssueKind::StringReused));
    CHECK(has(IssueKind::TieWithoutPrevious));
    CHECK_FALSE(has(IssueKind::VoiceIncomplete)); // voice 0 of measure 1 is now complete

    const auto mismatch = std::ranges::find_if(
        issues, [](const Issue& i) { return i.kind == IssueKind::FretMismatch; });
    CHECK(mismatch->measure == 1);
    CHECK(mismatch->beat == 1);
    CHECK(mismatch->note == 0);
}

TEST_CASE("Validation flags fret positions where they cannot exist", "[core][validation]") {
    Song song;
    song.addTrack(Track::fromPreset(*findInstrumentPreset("electric-bass")));
    song.addTrack(Track::fromPreset(*findInstrumentPreset("piano")));
    song.appendMeasures(1);
    Note highString = Note{.pitch = Pitch(Step::E, 0, 4),
                           .position = ghostnote::core::FretPosition{.string = 5, .fret = 0}};
    song.track(0).staff(0).measure(0).voices[0].beats.push_back(
        Beat{.duration = Duration(NoteValue::Whole), .notes = {highString}});
    Note fretOnPiano =
        Note{.pitch = Pitch{}, .position = ghostnote::core::FretPosition{.string = 1, .fret = 0}};
    song.track(1).staff(0).measure(0).voices[0].beats.push_back(
        Beat{.duration = Duration(NoteValue::Whole), .notes = {fretOnPiano}});

    const auto issues = validate(song);
    REQUIRE(issues.size() == 2);
    CHECK(issues[0].kind == IssueKind::StringOutOfRange);
    CHECK(issues[0].track == 0);
    CHECK(issues[1].kind == IssueKind::PositionWithoutTuning);
    CHECK(issues[1].track == 1);
}

namespace {

using ghostnote::core::Fraction;

// The durations of a voice's beats, as text.
Texts durationsOf(const Voice& voice) {
    Texts texts;
    for (const Beat& beat : voice.beats) {
        texts.push_back(beat.duration.toString());
    }
    return texts;
}

} // namespace

TEST_CASE("Splitting a beat ties its notes on from where a beat must start",
          "[core][validation][split]") {
    // ADR-0096: the first part keeps what the beat holds; the others tie its
    // notes on and carry what spans beats.
    using ghostnote::core::splitBeatAt;
    Note c{.pitch = Pitch::fromMidi(60)};
    c.effects.letRing = true;
    c.effects.staccato = true;
    c.effects.dynamic = ghostnote::core::Dynamic::P;
    Beat whole{.duration = Duration(NoteValue::Whole), .notes = {c}};
    whole.effects.hairpin = ghostnote::core::Hairpin::Crescendo;
    whole.effects.pedal = ghostnote::core::Pedal::Change;
    whole.effects.strum = ghostnote::core::Strum::Down;
    whole.text = ghostnote::core::SharedOptional<std::string>(std::string("dolce"));
    Voice voice{.beats = {whole}};

    const auto split = splitBeatAt(voice, Fraction(3, 8));
    REQUIRE(split.has_value());
    CHECK(split->first == 0);
    CHECK(split->at == 1);
    CHECK(split->added == 2);
    CHECK(durationsOf(voice) == Texts{"4.", "2", "8"});
    CHECK(voice.length() == Fraction(1));
    const Beat& first = voice.beats[0];
    CHECK(first.notes.at(0).effects == c.effects);
    CHECK(first.effects.strum == ghostnote::core::Strum::Down);
    CHECK(first.effects.pedal == ghostnote::core::Pedal::Change);
    REQUIRE(first.text);
    for (std::size_t b = 1; b < voice.beats.size(); ++b) {
        const Beat& part = voice.beats[b];
        REQUIRE(part.notes.size() == 1);
        const Note& note = part.notes[0];
        CHECK(note.pitch == c.pitch);
        CHECK(note.effects.tiedFromPrevious);
        CHECK(note.effects.letRing);
        CHECK_FALSE(note.effects.staccato);
        CHECK(note.effects.dynamic == ghostnote::core::Dynamic::P);
        CHECK(part.effects.hairpin == ghostnote::core::Hairpin::Crescendo);
        CHECK(part.effects.pedal == ghostnote::core::Pedal::Down);
        CHECK(part.effects.strum == ghostnote::core::Strum::None);
        CHECK_FALSE(part.text);
    }
}

TEST_CASE("Splitting a beat: rests split into rests, a beat that starts there stays",
          "[core][validation][split]") {
    using ghostnote::core::splitBeatAt;
    Voice voice = voiceOf({"2", "2"});
    voice.beats[0].notes.clear();
    const auto split = splitBeatAt(voice, Fraction(1, 4));
    REQUIRE(split.has_value());
    CHECK(split->first == 0);
    CHECK(split->at == 1);
    CHECK(split->added == 1);
    CHECK(durationsOf(voice) == Texts{"4", "4", "2"});
    CHECK(voice.beats[1].isRest());

    const auto there = splitBeatAt(voice, Fraction(1, 2));
    REQUIRE(there.has_value());
    CHECK(there->first == 2);
    CHECK(there->at == 2);
    CHECK(there->added == 0);
    CHECK(durationsOf(voice) == Texts{"4", "4", "2"});
}

TEST_CASE("Splitting a beat leaves what would sound different alone", "[core][validation][split]") {
    // Tuplets, fermatas, breath marks, whammy bars, bends and slides out
    // belong to the whole beat; past the voice's end nothing sounds.
    using ghostnote::core::splitBeatAt;
    const auto refused = [](Voice voice, const Fraction& onset) {
        const Voice before = voice;
        const bool split = splitBeatAt(voice, onset).has_value();
        CHECK(voice == before);
        return !split;
    };
    CHECK(refused(voiceOf({"4*3:2", "4*3:2", "4*3:2"}), Fraction(1, 12)));
    CHECK(refused(voiceOf({"2"}), Fraction(3, 4)));
    Voice held = voiceOf({"1"});
    held.beats[0].effects.fermata = ghostnote::core::Fermata::Normal;
    CHECK(refused(held, Fraction(1, 2)));
    Voice breath = voiceOf({"1"});
    breath.beats[0].effects.breath = ghostnote::core::Breath::Comma;
    CHECK(refused(breath, Fraction(1, 2)));
    Voice whammy = voiceOf({"1"});
    whammy.beats[0].effects.whammyBar = ghostnote::core::BendCurve::bend(-100);
    CHECK(refused(whammy, Fraction(1, 2)));
    Voice bent = voiceOf({"1"});
    bent.beats[0].notes[0].effects.bend = ghostnote::core::BendCurve::bend(100);
    CHECK(refused(bent, Fraction(1, 2)));
    Voice slide = voiceOf({"1"});
    slide.beats[0].notes[0].effects.slideOut = ghostnote::core::SlideOut::Downwards;
    CHECK(refused(slide, Fraction(1, 2)));
}
