// SPDX-License-Identifier: AGPL-3.0-or-later
#include "time_ruler.hpp"

#include <ghostnote/audio/sequence.hpp>
#include <ghostnote/core/song.hpp>

#include "score_document.hpp"
#include <QFontMetricsF>
#include <QPainter>
#include <QPen>
#include <QQuickWindow>
#include <QSGFlatColorMaterial>
#include <QSGGeometry>
#include <QSGGeometryNode>
#include <QString>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <memory>

namespace ghostnote::app {

namespace {

// Beats are marked while they stand this many pixels apart.
constexpr double kBeatRoom = 6.0;

std::atomic<int> rulerPaints{0};

// A line `x` pixels in, on the middle of a device pixel, so that it stays one
// pixel wide.
float onPixel(float x, qreal ratio) {
    return static_cast<float>((std::floor(static_cast<qreal>(x) * ratio) + 0.5) / ratio);
}

// A node drawing lines in one colour, made empty.
QSGGeometryNode* lines() {
    auto* node = new QSGGeometryNode;
    auto* geometry = new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(), 0);
    geometry->setDrawingMode(QSGGeometry::DrawLines);
    geometry->setLineWidth(1.0f);
    node->setGeometry(geometry);
    node->setMaterial(new QSGFlatColorMaterial);
    node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
    return node;
}

} // namespace

bool TimeView::mark(double beatRoom, double numberRoom) {
    std::vector<TimeMark> marks;
    if (document_ != nullptr) {
        const std::shared_ptr<const audio::Sequence> sequence = document_->sequence();
        const std::shared_ptr<const core::Song> song = document_->sequenceSong();
        if (sequence && song) {
            marks = timeMarks(*sequence, *song, window_, beatRoom, numberRoom);
        }
    }
    if (marks == marks_) {
        return false;
    }
    marks_ = std::move(marks);
    return true;
}

// ---- TimeRuler ----------------------------------------------------------------

TimeRuler::TimeRuler(QQuickItem* parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
}

void TimeRuler::setDocument(ScoreDocument* document) {
    if (document == document_) {
        return;
    }
    if (document_ != nullptr) {
        disconnect(document_, nullptr, this, nullptr);
    }
    document_ = document;
    if (document_ != nullptr) {
        // A new sequence moves the measures; a song edit may rename a
        // section, which plays as before.
        connect(document_, &ScoreDocument::sequenceChanged, this, [this] { refresh(false); });
        connect(document_, &ScoreDocument::songChanged, this, [this] { refresh(true); });
    }
    refresh(true);
    emit documentChanged();
}

void TimeRuler::setStart(double start) {
    if (start != window_.start) {
        window_.start = start;
        refresh(false);
        emit viewChanged();
    }
}

void TimeRuler::setPixelsPerSecond(double pixels) {
    if (pixels != window_.pixelsPerSecond && pixels > 0.0) {
        window_.pixelsPerSecond = pixels;
        refresh(false);
        emit viewChanged();
    }
}

void TimeRuler::setInk(const QColor& colour) {
    if (colour != ink_) {
        ink_ = colour;
        refresh(true);
        emit coloursChanged();
    }
}

void TimeRuler::setTick(const QColor& colour) {
    if (colour != tick_) {
        tick_ = colour;
        refresh(true);
        emit coloursChanged();
    }
}

void TimeRuler::setSection(const QColor& colour) {
    if (colour != section_) {
        section_ = colour;
        refresh(true);
        emit coloursChanged();
    }
}

void TimeRuler::setFont(const QFont& font) {
    if (font != font_) {
        font_ = font;
        refresh(true);
        emit coloursChanged();
    }
}

int TimeRuler::paints() {
    return rulerPaints.load();
}

void TimeRuler::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        window_.width = newGeometry.width();
        refresh(true);
    }
}

void TimeRuler::refresh(bool always) {
    // A number as wide as the song's last, and room around it.
    const QFontMetricsF metrics(font_);
    const std::shared_ptr<const core::Song> song =
        document_ != nullptr ? document_->sequenceSong() : nullptr;
    const double numberRoom =
        metrics.horizontalAdvance(QString::number(song ? song->measureCount() : 1)) + 10.0;
    if (mark(kBeatRoom, numberRoom) || always) {
        update();
    }
}

void TimeRuler::paint(QPainter* painter) {
    rulerPaints.fetch_add(1);
    const std::shared_ptr<const core::Song> song =
        document_ != nullptr ? document_->sequenceSong() : nullptr;
    const std::vector<TimeMark>& shown = marks();
    if (!song || shown.empty()) {
        emit painted();
        return;
    }
    const QFontMetricsF metrics(font_);
    painter->setFont(font_);
    const qreal bottom = height();
    // Measures reach from the middle down; beats are short ticks.
    const qreal measureTop = std::round(bottom * 0.45);
    const qreal beatTop = bottom - 5.0;
    for (std::size_t index = 0; index < shown.size(); ++index) {
        const TimeMark& mark = shown[index];
        const qreal x = std::floor(static_cast<qreal>(mark.x)) + 0.5;
        painter->setPen(QPen(tick_, 1.0));
        painter->drawLine(QPointF(x, mark.beat == 0 ? measureTop : beatTop), QPointF(x, bottom));
        if (mark.beat != 0) {
            continue;
        }
        if (mark.numbered) {
            painter->setPen(ink_);
            painter->drawText(QPointF(x + 3.0, bottom - 4.0), QString::number(mark.measure + 1));
        }
        if (mark.section) {
            // Its name runs to the next section, or to the edge.
            qreal room = width() - x - 6.0;
            for (std::size_t next = index + 1; next < shown.size(); ++next) {
                if (shown[next].section) {
                    room = static_cast<qreal>(shown[next].x) - x - 6.0;
                    break;
                }
            }
            painter->setPen(QPen(section_, 2.0));
            painter->drawLine(QPointF(x + 0.5, 1.0), QPointF(x + 0.5, measureTop));
            const QString name = QString::fromStdString(song->measureHeader(mark.measure).section);
            painter->drawText(QPointF(x + 5.0, metrics.ascent() + 1.0),
                              metrics.elidedText(name, Qt::ElideRight, std::max(0.0, room)));
        }
    }
    emit painted();
}

// ---- TimeGrid -----------------------------------------------------------------

TimeGrid::TimeGrid(QQuickItem* parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
}

void TimeGrid::setDocument(ScoreDocument* document) {
    if (document == document_) {
        return;
    }
    if (document_ != nullptr) {
        disconnect(document_, nullptr, this, nullptr);
    }
    document_ = document;
    if (document_ != nullptr) {
        connect(document_, &ScoreDocument::sequenceChanged, this, [this] { refresh(false); });
    }
    refresh(true);
    emit documentChanged();
}

void TimeGrid::setStart(double start) {
    if (start != window_.start) {
        window_.start = start;
        refresh(false);
        emit viewChanged();
    }
}

void TimeGrid::setPixelsPerSecond(double pixels) {
    if (pixels != window_.pixelsPerSecond && pixels > 0.0) {
        window_.pixelsPerSecond = pixels;
        refresh(false);
        emit viewChanged();
    }
}

void TimeGrid::setMeasureLine(const QColor& colour) {
    if (colour != measureLine_) {
        measureLine_ = colour;
        refresh(true);
        emit coloursChanged();
    }
}

void TimeGrid::setBeatLine(const QColor& colour) {
    if (colour != beatLine_) {
        beatLine_ = colour;
        refresh(true);
        emit coloursChanged();
    }
}

void TimeGrid::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        window_.width = newGeometry.width();
        refresh(true);
    }
}

void TimeGrid::refresh(bool always) {
    if (mark(kBeatRoom, 0.0) || always) {
        update();
    }
}

QSGNode* TimeGrid::updatePaintNode(QSGNode* old, UpdatePaintNodeData* /*data*/) {
    QSGNode* root = old;
    if (root == nullptr) {
        root = new QSGNode;
        root->appendChildNode(lines()); // the measures
        root->appendChildNode(lines()); // their beats
    }
    const qreal ratio = window() != nullptr ? window()->effectiveDevicePixelRatio() : 1.0;
    const auto bottom = static_cast<float>(height());
    const std::vector<TimeMark>& shown = marks();
    int measures = 0;
    for (const TimeMark& mark : shown) {
        measures += mark.beat == 0 ? 1 : 0;
    }
    const int beats = static_cast<int>(shown.size()) - measures;
    const std::array colours{measureLine_, beatLine_};
    const std::array counts{measures, beats};
    for (int which = 0; which < 2; ++which) {
        auto* node = static_cast<QSGGeometryNode*>(root->childAtIndex(which));
        QSGGeometry* geometry = node->geometry();
        geometry->allocate(2 * counts.at(static_cast<std::size_t>(which)));
        QSGGeometry::Point2D* point = geometry->vertexDataAsPoint2D();
        for (const TimeMark& mark : shown) {
            if ((mark.beat == 0) != (which == 0)) {
                continue;
            }
            const float x = onPixel(mark.x, ratio);
            (point++)->set(x, 0.0f);
            (point++)->set(x, bottom);
        }
        auto* material = static_cast<QSGFlatColorMaterial*>(node->material());
        if (material->color() != colours.at(static_cast<std::size_t>(which))) {
            material->setColor(colours.at(static_cast<std::size_t>(which)));
            node->markDirty(QSGNode::DirtyMaterial);
        }
        node->markDirty(QSGNode::DirtyGeometry);
    }
    return root;
}

} // namespace ghostnote::app
