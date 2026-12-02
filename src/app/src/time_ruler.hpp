// SPDX-License-Identifier: AGPL-3.0-or-later
// The lower panel's ruler and the grid under its lanes (ADR-0265), drawn from
// the sequence playback holds.
#pragma once

#include "lower_panel.hpp"
#include <QColor>
#include <QFont>
#include <QPointer>
#include <QQuickItem>
#include <QQuickPaintedItem>
#include <QtQmlIntegration>

#include <vector>

class QPainter;

namespace ghostnote::app {

class ScoreDocument;

/// What the ruler and the grid share: the document whose sequence they mark,
/// and the window of time they show (TimeWindow, seconds at the written
/// tempo). Each works out the marks in view again when the sequence, the song
/// or the window changes, and draws again only when they differ.
class TimeView {
public:
    [[nodiscard]] ScoreDocument* document() const { return document_; }
    [[nodiscard]] TimeWindow shownTime() const { return window_; }
    /// The marks in view, as last worked out.
    [[nodiscard]] const std::vector<TimeMark>& marks() const { return marks_; }

protected:
    TimeView() = default;
    /// Works out the marks of `window`, beats `beatRoom` and numbers
    /// `numberRoom` pixels apart at least; whether they changed.
    bool mark(double beatRoom, double numberRoom);

    QPointer<ScoreDocument> document_;
    TimeWindow window_;

private:
    std::vector<TimeMark> marks_;
};

/// The ruler over the lower panel's lanes: a tick at each measure as it
/// plays, its written number where there is room, ticks at the beats while
/// they stand apart and the name of each section where it starts. Painted
/// whole, as one item.
class TimeRuler : public QQuickPaintedItem, public TimeView {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(ghostnote::app::ScoreDocument* document READ document WRITE setDocument NOTIFY
                   documentChanged)
    /// The time at the left edge, in seconds at the written tempo.
    Q_PROPERTY(double start READ start WRITE setStart NOTIFY viewChanged)
    Q_PROPERTY(
        double pixelsPerSecond READ pixelsPerSecond WRITE setPixelsPerSecond NOTIFY viewChanged)
    /// The numbers, the ticks and the sections' names.
    Q_PROPERTY(QColor ink READ ink WRITE setInk NOTIFY coloursChanged)
    Q_PROPERTY(QColor tick READ tick WRITE setTick NOTIFY coloursChanged)
    Q_PROPERTY(QColor section READ section WRITE setSection NOTIFY coloursChanged)
    Q_PROPERTY(QFont font READ font WRITE setFont NOTIFY coloursChanged)
    /// Ruler paints since the program started (for `ghostnote --smoke-test`).
    Q_PROPERTY(int paints READ paints NOTIFY painted)

public:
    explicit TimeRuler(QQuickItem* parent = nullptr);

    void setDocument(ScoreDocument* document);
    [[nodiscard]] double start() const noexcept { return window_.start; }
    void setStart(double start);
    [[nodiscard]] double pixelsPerSecond() const noexcept { return window_.pixelsPerSecond; }
    void setPixelsPerSecond(double pixels);
    [[nodiscard]] QColor ink() const { return ink_; }
    void setInk(const QColor& colour);
    [[nodiscard]] QColor tick() const { return tick_; }
    void setTick(const QColor& colour);
    [[nodiscard]] QColor section() const { return section_; }
    void setSection(const QColor& colour);
    [[nodiscard]] QFont font() const { return font_; }
    void setFont(const QFont& font);
    [[nodiscard]] static int paints();

    void paint(QPainter* painter) override;

signals:
    void documentChanged();
    void viewChanged();
    void coloursChanged();
    void painted();

protected:
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

private:
    // Works out the marks again and paints when they, or what else shows
    // (`always`), changed.
    void refresh(bool always);

    QColor ink_{Qt::black};
    QColor tick_{Qt::gray};
    QColor section_{Qt::darkMagenta};
    QFont font_;
};

/// The grid under the lower panel's lanes: a line at each measure as it plays
/// and fainter ones at its beats while they stand apart, across every lane,
/// as one item of lines.
class TimeGrid : public QQuickItem, public TimeView {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(ghostnote::app::ScoreDocument* document READ document WRITE setDocument NOTIFY
                   documentChanged)
    Q_PROPERTY(double start READ start WRITE setStart NOTIFY viewChanged)
    Q_PROPERTY(
        double pixelsPerSecond READ pixelsPerSecond WRITE setPixelsPerSecond NOTIFY viewChanged)
    Q_PROPERTY(QColor measureLine READ measureLine WRITE setMeasureLine NOTIFY coloursChanged)
    Q_PROPERTY(QColor beatLine READ beatLine WRITE setBeatLine NOTIFY coloursChanged)
    /// The lines' count as last drawn (for `ghostnote --smoke-test`).
    Q_PROPERTY(int lineCount READ lineCount NOTIFY viewChanged)

public:
    explicit TimeGrid(QQuickItem* parent = nullptr);

    void setDocument(ScoreDocument* document);
    [[nodiscard]] double start() const noexcept { return window_.start; }
    void setStart(double start);
    [[nodiscard]] double pixelsPerSecond() const noexcept { return window_.pixelsPerSecond; }
    void setPixelsPerSecond(double pixels);
    [[nodiscard]] QColor measureLine() const { return measureLine_; }
    void setMeasureLine(const QColor& colour);
    [[nodiscard]] QColor beatLine() const { return beatLine_; }
    void setBeatLine(const QColor& colour);
    [[nodiscard]] int lineCount() const { return static_cast<int>(marks().size()); }

signals:
    void documentChanged();
    void viewChanged();
    void coloursChanged();

protected:
    QSGNode* updatePaintNode(QSGNode* old, UpdatePaintNodeData* data) override;
    void geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) override;

private:
    void refresh(bool always);

    QColor measureLine_{Qt::gray};
    QColor beatLine_{Qt::lightGray};
};

} // namespace ghostnote::app
