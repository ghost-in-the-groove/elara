// SPDX-License-Identifier: AGPL-3.0-or-later
#include "measuring.hpp"

#include "score_page.hpp"
#include "spread.hpp"
#include <QAbstractEventDispatcher>
#include <QMetaObject>
#include <QStringList>
#include <QThread>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <utility>

// Types a key into a window as the system does, shortcuts included (as in
// startup.cpp).
Q_GUI_EXPORT void qt_handleKeyEvent(QWindow* window, QEvent::Type type, int key,
                                    Qt::KeyboardModifiers modifiers, const QString& text,
                                    bool autorepeat, ushort count);

namespace ghostnote::app {

namespace {

// How long a typed note may take to be shown before it counts as missed.
constexpr int kNoteTimeoutMilliseconds = 3000;
// How often the cycles look whether their step is done, and how long one may
// take.
constexpr int kCycleTickMilliseconds = 20;
constexpr qint64 kCycleStepTimeoutMilliseconds = 60000;
// How long the cycles keep still after a mark, while the script reads the
// process's counters.
constexpr qint64 kMarkStillMilliseconds = 500;
constexpr double kNanosecondsPerMillisecond = 1e6;

void pressKey(QWindow* window, int key, const QString& text) {
    for (const QEvent::Type type : {QEvent::KeyPress, QEvent::KeyRelease}) {
        qt_handleKeyEvent(window, type, key, Qt::NoModifier, text, false, 1);
    }
}

QString spreadText(std::vector<double>& values) {
    const Spread spread = spreadOf(values);
    return QStringLiteral("median %1 ms, 95th percentile %2 ms, worst %3 ms")
        .arg(spread.median, 0, 'f', 1)
        .arg(spread.p95, 0, 'f', 1)
        .arg(spread.worst, 0, 'f', 1);
}

} // namespace

ActivityCount::ActivityCount(QQuickWindow* window) : QObject(window) {
    if (auto* dispatcher = QAbstractEventDispatcher::instance(thread()); dispatcher != nullptr) {
        connect(dispatcher, &QAbstractEventDispatcher::aboutToBlock, this,
                [count = wakeUps_] { ++*count; });
    }
    if (window != nullptr) {
        connect(
            window, &QQuickWindow::frameSwapped, this, [count = frames_] { ++*count; },
            Qt::DirectConnection);
    }
}

KeyTimes::KeyTimes(QQuickWindow* window, ScoreDocument* document, int count, int pace,
                   std::function<void(const QString&)> done)
    : QObject(window), window_(window), document_(document), count_(count), pace_(pace),
      done_(std::move(done)) {
    wait_.setSingleShot(true);
    connect(&wait_, &QTimer::timeout, this, &KeyTimes::type);
    timeout_.setSingleShot(true);
    timeout_.setInterval(kNoteTimeoutMilliseconds);
    connect(&timeout_, &QTimer::timeout, this, &KeyTimes::missed);
    if (document_ != nullptr) {
        connect(document_, &ScoreDocument::layoutChanged, this, [this] {
            Stage layout = Stage::Layout;
            if (stage_.compare_exchange_strong(layout, Stage::Paint)) {
                layoutAt_ = clock_.nsecsElapsed();
            }
        });
    }
    if (window_ != nullptr) {
        // On the render thread while the interface thread waits: the pages as
        // they are now go into the frame being drawn. Once the layout came and
        // no page is left painting, that frame shows the note.
        connect(
            window_, &QQuickWindow::afterSynchronizing, this,
            [this] {
                Stage paint = Stage::Paint;
                if (ScorePage::paintingCount() == 0 &&
                    ScorePage::paintCount() > paintsBefore_.load()) {
                    stage_.compare_exchange_strong(paint, Stage::Frame);
                }
            },
            Qt::DirectConnection);
        connect(
            window_, &QQuickWindow::frameSwapped, this,
            [this] {
                Stage frame = Stage::Frame;
                if (stage_.compare_exchange_strong(frame, Stage::Shown)) {
                    frameAt_ = clock_.nsecsElapsed();
                    QMetaObject::invokeMethod(this, &KeyTimes::shown, Qt::QueuedConnection);
                }
            },
            Qt::DirectConnection);
    }
}

void KeyTimes::start() {
    clock_.start();
    type();
}

void KeyTimes::type() {
    if (window_ == nullptr || document_ == nullptr || typed_ >= count_) {
        finish();
        return;
    }
    ++typed_;
    // Never the digit typed just before, so that each note changes the song.
    const int digit = 1 + (typed_ % 9);
    paintsBefore_ = ScorePage::paintCount();
    keyAt_ = clock_.nsecsElapsed();
    stage_ = Stage::Layout;
    pressKey(window_, Qt::Key_0 + digit, QString::number(digit));
    // On to the next beat, which also ends the wait for a second digit.
    pressKey(window_, Qt::Key_Right, {});
    timeout_.start();
}

void KeyTimes::shown() {
    timeout_.stop();
    toLayout_.push_back(static_cast<double>(layoutAt_ - keyAt_) / kNanosecondsPerMillisecond);
    toFrame_.push_back(static_cast<double>(frameAt_.load() - keyAt_) / kNanosecondsPerMillisecond);
    stage_ = Stage::Idle;
    next();
}

void KeyTimes::missed() {
    // The frame may have come as the time ran out: then shown() is on its way.
    Stage now = stage_.load();
    while (now != Stage::Shown) {
        if (stage_.compare_exchange_weak(now, Stage::Idle)) {
            ++missed_;
            next();
            return;
        }
    }
}

void KeyTimes::next() {
    if (typed_ >= count_) {
        finish();
        return;
    }
    const qint64 since = (clock_.nsecsElapsed() - keyAt_) / 1'000'000;
    wait_.start(static_cast<int>(std::max<qint64>(0, pace_ - since)));
}

void KeyTimes::finish() {
    wait_.stop();
    timeout_.stop();
    // With no note shown there is no time to tell.
    const QString line =
        toFrame_.empty()
            ? QStringLiteral("keys: %1 typed, 0 shown").arg(typed_)
            : QStringLiteral("keys: %1 typed, %2 shown; to the frame: %3; to the layout: %4")
                  .arg(typed_)
                  .arg(typed_ - missed_)
                  .arg(spreadText(toFrame_), spreadText(toLayout_));
    if (done_) {
        auto done = std::move(done_);
        done_ = nullptr;
        done(line);
    }
}

UseCycles::UseCycles(QQuickWindow* window, DocumentSet* songs, QList<QUrl> files, int count,
                     std::function<void(bool ok, const QString& detail)> done)
    : QObject(window), window_(window), songs_(songs), files_(std::move(files)), count_(count),
      done_(std::move(done)) {
    timer_.setInterval(kCycleTickMilliseconds);
    connect(&timer_, &QTimer::timeout, this, &UseCycles::tick);
    if (songs_ != nullptr) {
        connect(songs_, &DocumentSet::failed, this, [this](const QString& message) {
            if (failure_.isEmpty()) {
                failure_ = message;
            }
        });
    }
}

void UseCycles::start() {
    if (songs_ == nullptr || files_.isEmpty()) {
        fail(QStringLiteral("no song to cycle through"));
        return;
    }
    clock_.start();
    // The welcome pane, before any song.
    settle(1000);
    mark(QStringLiteral("start"));
    for (int cycle = 1; cycle <= count_; ++cycle) {
        queueCycle(cycle);
    }
    timer_.start();
}

void UseCycles::tick() {
    while (!steps_.empty() && failure_.isEmpty()) {
        if (!steps_.front()()) {
            if (clock_.elapsed() - stepStarted_ > kCycleStepTimeoutMilliseconds) {
                fail(QStringLiteral("a step of the cycles took over %1 s")
                         .arg(kCycleStepTimeoutMilliseconds / 1000));
            }
            return;
        }
        steps_.pop_front();
        stepStarted_ = clock_.elapsed();
    }
    if (!failure_.isEmpty()) {
        fail(failure_);
        return;
    }
    timer_.stop();
    if (done_) {
        auto done = std::move(done_);
        done_ = nullptr;
        done(true, QStringLiteral("%1 cycles").arg(count_));
    }
}

void UseCycles::settle(qint64 pause) {
    steps_.emplace_back([this, pause] {
        const ScoreDocument* song = songs_ != nullptr ? songs_->current() : nullptr;
        return song != nullptr && clock_.elapsed() - stepStarted_ >= pause && !song->busy() &&
               song->status() != ScoreDocument::Status::Loading && ScorePage::paintingCount() == 0;
    });
}

void UseCycles::mark(const QString& name) {
    steps_.emplace_back([name] {
        std::printf("mark: %s\n", qPrintable(name));
        std::fflush(stdout);
        return true;
    });
    // The script reads the counters when the line comes: nothing moves until
    // it has, or it would see the next step under way.
    steps_.emplace_back(
        [this] { return clock_.elapsed() - stepStarted_ >= kMarkStillMilliseconds; });
}

void UseCycles::queueCycle(int cycle) {
    const QUrl file = files_[(cycle - 1) % files_.size()];
    const auto song = [this] {
        return songs_->current();
    };
    steps_.emplace_back([this, file] {
        songs_->open({file});
        return true;
    });
    settle();
    steps_.emplace_back([this, song, file] {
        if (song()->status() != ScoreDocument::Status::Ready) {
            failure_ = QStringLiteral("%1 did not open").arg(file.toLocalFile());
        }
        // Three notes typed as the digits and the right arrow type them.
        for (const int digit : {3, 5, 7}) {
            song()->typeDigit(digit);
            song()->moveCaret(ScoreDocument::CaretMove::NextBeat);
        }
        return true;
    });
    settle();
    using View = ScoreDocument::View;
    for (const View view : {View::Tablature, View::Standard, View::Both}) {
        steps_.emplace_back([song, view] {
            if (view == View::Standard || song()->hasTablature()) {
                song()->setView(view);
            }
            return true;
        });
        settle();
    }
    const std::vector<std::function<void(ScoreDocument*)>> changes{
        [](ScoreDocument* shown) {
            if (shown->trackNames().size() > 1) {
                shown->setTrack(ScoreDocument::kAllTracks);
            }
        },
        [](ScoreDocument* shown) { shown->setContinuous(true); },
        [](ScoreDocument* shown) { shown->setContinuous(false); },
        [](ScoreDocument* shown) { shown->setTrack(0); },
        [](ScoreDocument* shown) {
            while (shown->canUndo()) {
                shown->undo();
            }
        },
    };
    for (const auto& change : changes) {
        steps_.emplace_back([song, change] {
            change(song());
            return true;
        });
        settle();
    }
    settle(500);
    mark(QStringLiteral("cycle %1 open").arg(cycle));
    steps_.emplace_back([this] {
        songs_->close(songs_->currentIndex());
        return true;
    });
    // Back on the welcome pane: the one song left is empty.
    steps_.emplace_back([this, song] {
        return songs_->count() == 1 && song()->status() == ScoreDocument::Status::Empty;
    });
    settle(1000);
    mark(QStringLiteral("cycle %1 closed").arg(cycle));
}

void UseCycles::fail(const QString& why) {
    timer_.stop();
    steps_.clear();
    if (done_) {
        auto done = std::move(done_);
        done_ = nullptr;
        done(false, why);
    }
}

} // namespace ghostnote::app
