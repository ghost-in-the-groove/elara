// SPDX-License-Identifier: AGPL-3.0-or-later
#include "mix_changes.hpp"

#include <ghostnote/core/names.hpp>

#include <QPointF>
#include <QString>
#include <QVariantList>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

namespace ghostnote::app {

namespace {

/// Whole notes from the start of the song to places met in order: each
/// measure's length is added once, so a track's changes, in order, take one
/// pass over the measures.
class Places {
public:
    explicit Places(const core::Song& song) : song_(song) {}

    [[nodiscard]] core::Fraction at(std::size_t measure, const core::Fraction& offset) {
        measure = std::min(measure, song_.measureCount());
        if (measure < next_) { // back: from the start again
            next_ = 0;
            start_ = {};
        }
        for (; next_ < measure; ++next_) {
            start_ += song_.measureHeader(next_).timeSignature.measureLength();
        }
        return start_ + offset;
    }

private:
    const core::Song& song_;
    std::size_t next_ = 0;
    core::Fraction start_;
};

/// The track's mix, and its instrument's program: the value before a
/// parameter's first change.
double startValue(const core::Track& track, core::MixParameter parameter) {
    switch (parameter) {
    case core::MixParameter::Volume:
        return track.mix().volume;
    case core::MixParameter::Pan:
        return track.mix().pan;
    case core::MixParameter::Program:
        return static_cast<double>(track.instrument().midiProgram);
    }
    return 0.0;
}

/// Where `value` of `parameter` stands on its lane, from the top: volume up
/// from the bottom, pan up for left.
double laneHeight(core::MixParameter parameter, double value) {
    return parameter == core::MixParameter::Volume ? 1.0 - value : (1.0 + value) / 2.0;
}

} // namespace

std::optional<core::MixParameter> laneParameter(const QString& name) {
    const std::optional<core::MixParameter> parameter =
        core::parseName<core::MixParameter>(name.toStdString());
    if (parameter == core::MixParameter::Program) {
        return std::nullopt;
    }
    return parameter;
}

bool hasMixLane(const core::Track& track) {
    return std::ranges::any_of(track.mixChanges(), [](const core::MixChange& change) {
        return change.parameter != core::MixParameter::Program;
    });
}

std::optional<BeatTime> caretBeatTime(const core::Song& song, const core::Caret& caret) {
    if (caret.track >= song.trackCount() || caret.measure >= song.measureCount()) {
        return std::nullopt;
    }
    const core::Track& track = song.track(caret.track);
    if (caret.staff >= track.staffCount() || caret.voice >= core::Measure::kMaxVoices) {
        return std::nullopt;
    }
    const core::Voice& voice = track.staff(caret.staff).measure(caret.measure).voices[caret.voice];
    const std::size_t beats = voice.beats.size();
    const core::Fraction end = song.measureHeader(caret.measure).timeSignature.measureLength();
    BeatTime time{.measure = caret.measure};
    if (caret.beat < beats) {
        time.from = voice.startOf(caret.beat);
        time.to = caret.beat + 1 < beats ? voice.startOf(caret.beat + 1) : voice.length();
    } else {
        time.from = voice.length();
        time.to = end;
    }
    time.room = time.from < end;
    time.to = std::min(time.to, end);
    return time;
}

std::size_t beatHolding(const core::Voice& voice, const core::Fraction& offset) {
    core::Fraction end;
    for (std::size_t beat = 0; beat < voice.beats.size(); ++beat) {
        end += voice.beats[beat].duration.length();
        if (offset < end) {
            return beat;
        }
    }
    return voice.beats.size(); // the free slot, from the end of the last beat
}

std::optional<std::size_t> mixChangeIn(const core::Song& song, std::size_t track,
                                       core::MixParameter parameter, const BeatTime& time) {
    if (!time.room || track >= song.trackCount()) {
        return std::nullopt;
    }
    const std::vector<core::MixChange>& changes = song.track(track).mixChanges();
    for (std::size_t i = 0; i < changes.size(); ++i) {
        const core::MixChange& change = changes[i];
        if (change.parameter == parameter && change.measure == time.measure &&
            change.offset >= time.from && change.offset < time.to) {
            return i;
        }
    }
    return std::nullopt;
}

double mixValueAt(const core::Song& song, std::size_t track, core::MixParameter parameter,
                  std::size_t measure, const core::Fraction& offset) {
    const core::Track& of = song.track(track);
    const core::Fraction at = Places(song).at(measure, offset);
    Places places(song);
    double value = startValue(of, parameter);
    const core::MixChange* last = nullptr;
    core::Fraction lastAt;
    for (const core::MixChange& change : of.mixChanges()) {
        if (change.parameter != parameter) {
            continue;
        }
        const core::Fraction where = places.at(change.measure, change.offset);
        if (where > at) {
            if (last == nullptr || !last->gradual) {
                return value;
            }
            const double share = ((at - lastAt) / (where - lastAt)).toDouble();
            return last->value + ((change.value - last->value) * share);
        }
        last = &change;
        lastAt = where;
        value = change.value;
    }
    return value;
}

double mixValue(core::MixParameter parameter, double value) {
    const double low = parameter == core::MixParameter::Volume ? 0.0 : -1.0;
    return std::round(std::clamp(value, low, 1.0) * 100.0) / 100.0;
}

std::vector<core::MixChange> withMixAt(const core::Song& song, std::size_t track,
                                       core::MixParameter parameter, const BeatTime& time,
                                       double value) {
    std::vector<core::MixChange> changes = song.track(track).mixChanges();
    if (!time.room) {
        return changes;
    }
    if (const std::optional<std::size_t> here = mixChangeIn(song, track, parameter, time)) {
        changes[*here].value = mixValue(parameter, value);
        return changes;
    }
    changes.push_back({.measure = time.measure,
                       .offset = time.from,
                       .parameter = parameter,
                       .value = mixValue(parameter, value),
                       .gradual = false});
    std::ranges::sort(changes, core::mixChangeBefore);
    return changes;
}

std::vector<core::MixChange> withGradualAt(const core::Song& song, std::size_t track,
                                           core::MixParameter parameter, const BeatTime& time,
                                           bool gradual) {
    std::vector<core::MixChange> changes = song.track(track).mixChanges();
    if (const std::optional<std::size_t> here = mixChangeIn(song, track, parameter, time)) {
        changes[*here].gradual = gradual;
    }
    return changes;
}

std::vector<core::MixChange> withoutMixAt(const core::Song& song, std::size_t track,
                                          core::MixParameter parameter, const BeatTime& time) {
    std::vector<core::MixChange> changes = song.track(track).mixChanges();
    if (const std::optional<std::size_t> here = mixChangeIn(song, track, parameter, time)) {
        changes.erase(changes.begin() + static_cast<std::ptrdiff_t>(*here));
    }
    return changes;
}

std::vector<core::MixChange> withSoundAt(const core::Song& song, std::size_t track,
                                         const BeatTime& time, int program) {
    constexpr core::MixParameter kProgram = core::MixParameter::Program;
    if (!time.room) {
        return song.track(track).mixChanges();
    }
    const std::optional<std::size_t> here = mixChangeIn(song, track, kProgram, time);
    const core::Fraction at = here ? song.track(track).mixChanges()[*here].offset : time.from;
    std::vector<core::MixChange> changes = withoutMixAt(song, track, kProgram, time);
    // The program in force before the beat: the last change before its time.
    int before = song.track(track).instrument().midiProgram;
    for (const core::MixChange& change : changes) {
        if (change.measure > time.measure ||
            (change.measure == time.measure && change.offset >= time.from)) {
            break;
        }
        if (change.parameter == kProgram) {
            before = static_cast<int>(change.value);
        }
    }
    if (program != before) {
        changes.push_back({.measure = time.measure,
                           .offset = at,
                           .parameter = kProgram,
                           .value = static_cast<double>(program)});
        std::ranges::sort(changes, core::mixChangeBefore);
    }
    return changes;
}

QVariantMap mixLanes(const core::Song& song, std::size_t track) {
    QVariantMap lanes;
    const core::Track& of = song.track(track);
    const double length = song.length().toDouble();
    if (of.mixChanges().empty() || length <= 0.0) {
        return lanes;
    }
    const std::vector<core::MixChange>& changes = of.mixChanges();
    // Where each change is across the song, in one pass over the measures.
    std::vector<double> across;
    across.reserve(changes.size());
    Places places(song);
    for (const core::MixChange& change : changes) {
        across.push_back(places.at(change.measure, change.offset).toDouble() / length);
    }
    for (const core::MixParameter parameter :
         std::array{core::MixParameter::Volume, core::MixParameter::Pan}) {
        double value = startValue(of, parameter);
        bool gradual = false;
        QVariantList line{QPointF(0.0, laneHeight(parameter, value))};
        QVariantList dots;
        for (std::size_t i = 0; i < changes.size(); ++i) {
            const core::MixChange& change = changes[i];
            if (change.parameter != parameter) {
                continue;
            }
            const double x = across[i];
            if (!gradual) {
                line.append(QPointF(x, laneHeight(parameter, value))); // held until here
            }
            const double y = laneHeight(parameter, change.value);
            line.append(QPointF(x, y));
            dots.append(
                QVariantMap{{QStringLiteral("index"), static_cast<int>(i)},
                            {QStringLiteral("x"), x},
                            {QStringLiteral("y"), y},
                            {QStringLiteral("measure"), static_cast<int>(change.measure) + 1},
                            {QStringLiteral("value"), change.value},
                            {QStringLiteral("gradual"), change.gradual}});
            value = change.value;
            gradual = change.gradual;
        }
        if (dots.isEmpty()) {
            continue;
        }
        // The last change holds to the end, a gradual one too.
        line.append(QPointF(1.0, laneHeight(parameter, value)));
        const std::string_view name = core::nameOf(parameter);
        lanes.insert(QString::fromLatin1(name.data(), static_cast<qsizetype>(name.size())),
                     QVariantMap{{QStringLiteral("line"), line}, {QStringLiteral("dots"), dots}});
    }
    return lanes;
}

} // namespace ghostnote::app
