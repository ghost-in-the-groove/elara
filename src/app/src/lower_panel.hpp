// SPDX-License-Identifier: AGPL-3.0-or-later
// The lower panel's time axis, the marks of its ruler and grid, and its lanes
// (ADR-0265), apart from QML so that they are tested.
#pragma once

#include <QAbstractListModel>
#include <QByteArray>
#include <QHash>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <array>
#include <cstdint>
#include <vector>

namespace ghostnote::audio {
class Sequence;
} // namespace ghostnote::audio

namespace ghostnote::core {
class Song;
} // namespace ghostnote::core

namespace ghostnote::app {

/// What the lower panel shows of the song as it is played: `width` pixels from
/// `start`, `pixelsPerSecond` a second. Its seconds are at the written tempo:
/// the sequence's own times its speed, so that the practice speed does not
/// stretch the panel.
struct TimeWindow {
    double start = 0.0;
    double pixelsPerSecond = 40.0;
    double width = 0.0;

    [[nodiscard]] double x(double seconds) const noexcept {
        return (seconds - start) * pixelsPerSecond;
    }
    [[nodiscard]] double seconds(double x) const noexcept { return start + x / pixelsPerSecond; }
    [[nodiscard]] double end() const noexcept { return seconds(width); }
};

/// Where a played measure or one of its beats starts in a time window: a line
/// of the grid under the lanes and a tick of the ruler.
struct TimeMark {
    float x = 0.0f;
    std::uint32_t measure = 0; ///< the written measure, from 0
    std::uint16_t beat = 0;    ///< 0 at the measure's start, else its beat from 1
    bool numbered = false;     ///< the ruler writes the measure's number here
    bool section = false;      ///< the measure's section (its header's) starts here
    friend bool operator==(const TimeMark&, const TimeMark&) = default;
};

/// The marks in `window` (from its left edge to before its right one) of the
/// measures `sequence` plays, `song` being the song it was built from: each
/// measure's start, then its beats (its time signature's pulse) while they
/// stand at least `beatRoom` pixels apart, in order. A measure is numbered
/// every 1, 2, 4... measures from the first, the fewest that leave its
/// narrowest measure in the window `numberRoom` pixels for a number; a
/// section is marked wherever its measure starts, each time it plays. Only the
/// measures played in the window are visited.
[[nodiscard]] std::vector<TimeMark> timeMarks(const audio::Sequence& sequence,
                                              const core::Song& song, const TimeWindow& window,
                                              double beatRoom, double numberRoom);

/// The lanes stacked under the lower panel's ruler (ADR-0265), in their order:
/// each named by an id that stays ("notes", "dynamics", "volume", "pan"),
/// shown or hidden, as tall as the player made it. Kept with the window as one
/// text (`state`), read back as far as it can be: a lane it does not mention,
/// or mentions in a way it cannot read, is as it first is.
class LowerLanes : public QAbstractListModel {
    Q_OBJECT
    /// The lanes as one text: "notes 1 200,dynamics 1 64,...", id, shown (1)
    /// or hidden (0) and height in pixels. Empty or unread, the lanes as they
    /// first are.
    Q_PROPERTY(QString state READ state WRITE setState NOTIFY changed)
    /// The heights of the lanes shown, together.
    Q_PROPERTY(int shownHeight READ shownHeight NOTIFY changed)
    /// The ids of the lanes shown, in their order.
    Q_PROPERTY(QStringList shownLanes READ shownLanes NOTIFY changed)

public:
    enum Role : int {
        LaneRole = Qt::UserRole + 1, ///< the lane's id
        NameRole,                    ///< its name, in the interface's language
        ShownRole,
        SizeRole, ///< its height in pixels
        SmallestRole,
    };
    Q_ENUM(Role)

    /// How tall a lane is at first, and at the least and the most.
    static constexpr int kNotesHeight = 200;
    static constexpr int kLaneHeight = 64;
    static constexpr int kSmallestNotes = 64;
    static constexpr int kSmallest = 32;
    static constexpr int kTallest = 1200;

    explicit LowerLanes(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    /// The lanes' ids, in their order.
    [[nodiscard]] static QStringList lanes();
    [[nodiscard]] QString state() const;
    void setState(const QString& state);
    [[nodiscard]] int shownHeight() const;
    [[nodiscard]] QStringList shownLanes() const;

    Q_INVOKABLE [[nodiscard]] bool isShown(const QString& lane) const;
    Q_INVOKABLE [[nodiscard]] int height(const QString& lane) const;
    /// Shows or hides a lane; nothing for a lane there is not.
    Q_INVOKABLE void show(const QString& lane, bool shown);
    /// Makes a lane `height` pixels tall, within its bounds.
    Q_INVOKABLE void resize(const QString& lane, int height);

signals:
    void changed();

private:
    struct Lane {
        bool shown = false;
        int height = 0;
    };
    [[nodiscard]] static Lane first(std::size_t index);
    [[nodiscard]] static int smallest(std::size_t index);
    [[nodiscard]] static int indexOf(const QString& lane);
    // Sets lane `index`, telling the views when it changed.
    void set(std::size_t index, Lane lane);

    std::array<Lane, 4> lanes_;
};

} // namespace ghostnote::app
