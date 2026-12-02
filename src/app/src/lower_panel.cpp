// SPDX-License-Identifier: AGPL-3.0-or-later
#include "lower_panel.hpp"

#include <ghostnote/audio/sequence.hpp>
#include <ghostnote/core/fraction.hpp>
#include <ghostnote/core/signature.hpp>
#include <ghostnote/core/song.hpp>

#include <QStringView>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <ranges>
#include <span>
#include <string_view>

namespace ghostnote::app {

namespace {

// Numbers every 1, 2, 4... measures, at most this many apart.
constexpr int kLargestStep = 1 << 16;

constexpr std::array<std::string_view, 4> kLaneIds{"notes", "dynamics", "volume", "pan"};

} // namespace

std::vector<TimeMark> timeMarks(const audio::Sequence& sequence, const core::Song& song,
                                const TimeWindow& window, double beatRoom, double numberRoom) {
    std::vector<TimeMark> marks;
    const std::span<const audio::PlayedMeasure> played = sequence.measures();
    if (played.empty() || !(window.width > 0.0) || !(window.pixelsPerSecond > 0.0)) {
        return marks;
    }
    // The window in the sequence's own seconds.
    const double speed = sequence.speed();
    const double from = window.start / speed;
    const double to = window.end() / speed;
    const auto first = std::ranges::partition_point(
        played, [from](const audio::PlayedMeasure& measure) { return measure.end <= from; });
    const auto last = std::ranges::partition_point(
        std::ranges::subrange(first, played.end()),
        [to](const audio::PlayedMeasure& measure) { return measure.start < to; });
    const std::span<const audio::PlayedMeasure> shown(first, last);
    if (shown.empty()) {
        return marks;
    }
    const double scale = speed * window.pixelsPerSecond; // pixels a second of the sequence
    double narrowest = (shown.front().end - shown.front().start) * scale;
    for (const audio::PlayedMeasure& measure : shown) {
        narrowest = std::min(narrowest, (measure.end - measure.start) * scale);
    }
    int step = 1;
    while (narrowest * step < numberRoom && step < kLargestStep) {
        step *= 2;
    }
    const auto at = [&window, speed](double seconds) {
        return static_cast<float>(window.x(seconds * speed));
    };
    const auto inside = [&window](float x) {
        return x >= 0.0f && static_cast<double>(x) < window.width;
    };
    for (const audio::PlayedMeasure& measure : shown) {
        const core::MeasureHeader& header = song.measureHeader(measure.measure);
        const auto written = static_cast<std::uint32_t>(measure.measure);
        if (const float x = at(measure.start); inside(x)) {
            marks.push_back({.x = x,
                             .measure = written,
                             .beat = 0,
                             .numbered = measure.measure % static_cast<std::size_t>(step) == 0,
                             .section = !header.section.empty()});
        }
        // The beats share the measure's time evenly, as its pulse shares its
        // length: a tempo change inside the measure moves them but a little.
        const core::TimeSignature& time = header.timeSignature;
        const double share = (time.pulseLength() / time.measureLength()).toDouble();
        const double length = measure.end - measure.start;
        if (!(share > 0.0) || length * share * scale < beatRoom) {
            continue;
        }
        std::uint16_t beat = 1;
        for (double fraction = share; fraction < 1.0 - 1e-9; fraction += share, ++beat) {
            if (const float x = at(measure.start + length * fraction); inside(x)) {
                marks.push_back({.x = x, .measure = written, .beat = beat});
            }
        }
    }
    return marks;
}

// ---- LowerLanes -------------------------------------------------------------

LowerLanes::LowerLanes(QObject* parent) : QAbstractListModel(parent) {
    for (std::size_t index = 0; index < lanes_.size(); ++index) {
        lanes_[index] = first(index);
    }
}

LowerLanes::Lane LowerLanes::first(std::size_t index) {
    // The notes and their dynamics show at first; the volume and the pan when
    // asked for.
    return index == 0 ? Lane{.shown = true, .height = kNotesHeight}
                      : Lane{.shown = index == 1, .height = kLaneHeight};
}

int LowerLanes::smallest(std::size_t index) {
    return index == 0 ? kSmallestNotes : kSmallest;
}

int LowerLanes::indexOf(const QString& lane) {
    const auto found = std::ranges::find_if(kLaneIds, [&lane](std::string_view id) {
        return lane == QLatin1StringView(id.data(), static_cast<qsizetype>(id.size()));
    });
    return found == kLaneIds.end() ? -1 : static_cast<int>(found - kLaneIds.begin());
}

QStringList LowerLanes::lanes() {
    QStringList out;
    for (const std::string_view id : kLaneIds) {
        out.append(QString::fromLatin1(id.data(), static_cast<qsizetype>(id.size())));
    }
    return out;
}

int LowerLanes::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(lanes_.size());
}

QVariant LowerLanes::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }
    const auto row = static_cast<std::size_t>(index.row());
    switch (role) {
    case LaneRole:
        return lanes().at(index.row());
    case NameRole: {
        const std::array names{tr("Notes"), tr("Dynamics"), tr("Volume"), tr("Pan")};
        return names.at(row);
    }
    case ShownRole:
        return lanes_.at(row).shown;
    case SizeRole:
        return lanes_.at(row).height;
    case SmallestRole:
        return smallest(row);
    default:
        return {};
    }
}

QHash<int, QByteArray> LowerLanes::roleNames() const {
    return {{LaneRole, "lane"},
            {NameRole, "name"},
            {ShownRole, "shown"},
            {SizeRole, "size"},
            {SmallestRole, "smallest"}};
}

QString LowerLanes::state() const {
    QStringList parts;
    const QStringList ids = lanes();
    for (std::size_t index = 0; index < lanes_.size(); ++index) {
        parts.append(QStringLiteral("%1 %2 %3")
                         .arg(ids.at(static_cast<qsizetype>(index)))
                         .arg(lanes_.at(index).shown ? 1 : 0)
                         .arg(lanes_.at(index).height));
    }
    return parts.join(QLatin1Char(','));
}

void LowerLanes::setState(const QString& state) {
    std::array<Lane, 4> read{};
    for (std::size_t index = 0; index < read.size(); ++index) {
        read[index] = first(index);
    }
    for (const QStringView part : QStringView(state).split(QLatin1Char(','))) {
        const auto words = part.trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (words.size() != 3) {
            continue;
        }
        const int index = indexOf(words.at(0).toString());
        bool readHeight = false;
        const int height = words.at(2).toInt(&readHeight);
        const bool readShown = words.at(1) == u"0" || words.at(1) == u"1";
        if (index < 0 || !readHeight || !readShown) {
            continue;
        }
        const auto at = static_cast<std::size_t>(index);
        read[at] = {.shown = words.at(1) == u"1",
                    .height = std::clamp(height, smallest(at), kTallest)};
    }
    for (std::size_t index = 0; index < read.size(); ++index) {
        set(index, read.at(index));
    }
}

int LowerLanes::shownHeight() const {
    int height = 0;
    for (const Lane& lane : lanes_) {
        height += lane.shown ? lane.height : 0;
    }
    return height;
}

QStringList LowerLanes::shownLanes() const {
    QStringList shown;
    const QStringList ids = lanes();
    for (std::size_t index = 0; index < lanes_.size(); ++index) {
        if (lanes_.at(index).shown) {
            shown.append(ids.at(static_cast<qsizetype>(index)));
        }
    }
    return shown;
}

bool LowerLanes::isShown(const QString& lane) const {
    const int index = indexOf(lane);
    return index >= 0 && lanes_.at(static_cast<std::size_t>(index)).shown;
}

int LowerLanes::height(const QString& lane) const {
    const int index = indexOf(lane);
    return index < 0 ? 0 : lanes_.at(static_cast<std::size_t>(index)).height;
}

void LowerLanes::show(const QString& lane, bool shown) {
    const int index = indexOf(lane);
    if (index < 0) {
        return;
    }
    const auto at = static_cast<std::size_t>(index);
    set(at, {.shown = shown, .height = lanes_.at(at).height});
}

void LowerLanes::resize(const QString& lane, int height) {
    const int index = indexOf(lane);
    if (index < 0) {
        return;
    }
    const auto at = static_cast<std::size_t>(index);
    set(at, {.shown = lanes_.at(at).shown, .height = std::clamp(height, smallest(at), kTallest)});
}

void LowerLanes::set(std::size_t index, Lane lane) {
    Lane& now = lanes_.at(index);
    if (now.shown == lane.shown && now.height == lane.height) {
        return;
    }
    now = lane;
    const QModelIndex row = this->index(static_cast<int>(index));
    emit dataChanged(row, row);
    emit changed();
}

} // namespace ghostnote::app
