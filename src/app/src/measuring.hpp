// SPDX-License-Identifier: AGPL-3.0-or-later
// What the checks that measure the app ask of it (scripts/usage.py): nothing
// here runs unless a check makes one.
#pragma once

#include "document_set.hpp"
#include "score_document.hpp"
#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QString>
#include <QTimer>
#include <QUrl>

#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <vector>

namespace ghostnote::app {

/// Counts, from when it is made, the times the interface thread's event loop
/// wakes up and the frames `window` shows: what the app does while a check
/// holds it open with nothing to do (`--hold`). A wake-up is counted when the
/// loop goes back to sleep: on Windows the dispatcher's `awake` comes twice
/// for each.
class ActivityCount : public QObject {
public:
    explicit ActivityCount(QQuickWindow* window);

    [[nodiscard]] int wakeUps() const { return wakeUps_->load(); }
    [[nodiscard]] int frames() const { return frames_->load(); }

private:
    // Shared with the connections, so that a frame counted on the render
    // thread while this is deleted counts into memory still alive.
    std::shared_ptr<std::atomic<int>> wakeUps_ = std::make_shared<std::atomic<int>>(0);
    std::shared_ptr<std::atomic<int>> frames_ = std::make_shared<std::atomic<int>>(0);
};

/// Types `count` frets at the caret of `window`'s score as a person would,
/// a digit and then the right arrow, one note every `pace` milliseconds and
/// never before the frame that shows the note before (`--type-notes`). Each
/// is timed from its key to the layout that holds it and to the frame that
/// shows it: the first frame drawn once that layout's pages are painted.
/// done() gets the line to print.
class KeyTimes : public QObject {
public:
    KeyTimes(QQuickWindow* window, ScoreDocument* document, int count, int pace,
             std::function<void(const QString&)> done);

    void start();

private:
    /// Where the note typed last has got to; written on the interface
    /// thread and read by the render thread as it draws.
    enum class Stage : std::uint8_t { Idle, Layout, Paint, Frame, Shown };

    void type();
    void shown();
    void missed();
    void next();
    void finish();

    QPointer<QQuickWindow> window_;
    QPointer<ScoreDocument> document_;
    int count_;
    int pace_;
    std::function<void(const QString&)> done_;
    QElapsedTimer clock_;
    QTimer wait_;    ///< until the next note
    QTimer timeout_; ///< for a note whose frame never comes
    std::atomic<Stage> stage_{Stage::Idle};
    std::atomic<int> paintsBefore_{0};
    std::atomic<qint64> frameAt_{0};
    qint64 keyAt_ = 0;
    qint64 layoutAt_ = 0;
    int typed_ = 0;
    int missed_ = 0;
    std::vector<double> toLayout_; ///< milliseconds
    std::vector<double> toFrame_;
};

/// Opens each of `files` in turn, `count` times in all, and each time edits
/// it, shows it in every view, undoes everything and closes it, printing a
/// "mark:" line once the song is open and settled and once it is closed and
/// the window is back on its welcome pane (`--cycles`): scripts/usage.py
/// reads the process's memory, threads and handles at each mark.
class UseCycles : public QObject {
public:
    UseCycles(QQuickWindow* window, DocumentSet* songs, QList<QUrl> files, int count,
              std::function<void(bool ok, const QString& detail)> done);

    void start();

private:
    /// One step of a cycle: true once it is done, false to be asked again
    /// on the next tick.
    using Step = std::function<bool()>;

    void tick();
    void queueCycle(int cycle);
    /// A step that waits until the song shown is laid out and its pages
    /// painted, at least `pause` milliseconds after the step before.
    void settle(qint64 pause = 150);
    /// A step that prints "mark: `name`", then one that keeps still while
    /// the script reads the process's counters.
    void mark(const QString& name);
    void fail(const QString& why);

    QPointer<QQuickWindow> window_;
    QPointer<DocumentSet> songs_;
    QList<QUrl> files_;
    int count_;
    std::function<void(bool, const QString&)> done_;
    QTimer timer_;
    QElapsedTimer clock_;
    std::deque<Step> steps_;
    qint64 stepStarted_ = 0;
    QString failure_;
};

} // namespace ghostnote::app
