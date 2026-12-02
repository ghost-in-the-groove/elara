// SPDX-License-Identifier: AGPL-3.0-or-later
#include "start_times.hpp"

#include "audio_controller.hpp"
#include <QMetaObject>
#include <QObject>
#include <QQuickWindow>
#include <QStringList>

#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <memory>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__linux__)
#include <unistd.h>

#include <ctime>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#include <sys/time.h>
#include <unistd.h>
#endif

namespace ghostnote::app {

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::array<std::string_view, 6> kNames{"main",   "application", "engine",
                                                 "loaded", "first frame", "sound restored"};

// When each point was reached on the steady clock; 0 until it is.
std::array<std::atomic<Clock::rep>, kNames.size()> reached{};

std::size_t indexOf(StartPoint point) noexcept {
    return static_cast<std::size_t>(point);
}

bool stamped(StartPoint point) noexcept {
    return reached[indexOf(point)].load() != 0;
}

double milliseconds(Clock::rep ticks) {
    return std::chrono::duration<double, std::milli>(Clock::duration(ticks)).count();
}

// The moments of `points` reached so far, from the process's creation where
// the system says, else from main.
std::vector<StartStamp> stampsOf(std::initializer_list<StartPoint> points, bool& fromProcess) {
    const Clock::rep now = Clock::now().time_since_epoch().count();
    const std::optional<double> age = processAgeMilliseconds();
    fromProcess = age.has_value();
    const Clock::rep main = reached[indexOf(StartPoint::Main)].load();
    std::vector<StartStamp> stamps;
    for (const StartPoint point : points) {
        const Clock::rep at = reached[indexOf(point)].load();
        if (at == 0) {
            continue;
        }
        stamps.push_back({kNames[indexOf(point)],
                          age ? *age - milliseconds(now - at) : milliseconds(at - main)});
    }
    return stamps;
}

void print(std::initializer_list<StartPoint> points) {
    bool fromProcess = false;
    const std::vector<StartStamp> stamps = stampsOf(points, fromProcess);
    std::printf("%s\n", qPrintable(startLine(stamps, fromProcess)));
    std::fflush(stdout);
}

} // namespace

bool stampStart(StartPoint point) noexcept {
    Clock::rep none = 0;
    return reached[indexOf(point)].compare_exchange_strong(none,
                                                           Clock::now().time_since_epoch().count());
}

std::optional<double> processAgeMilliseconds() {
#if defined(_WIN32)
    FILETIME creation{};
    FILETIME exited{};
    FILETIME kernel{};
    FILETIME user{};
    if (GetProcessTimes(GetCurrentProcess(), &creation, &exited, &kernel, &user) == 0) {
        return std::nullopt;
    }
    FILETIME now{};
    GetSystemTimePreciseAsFileTime(&now);
    const auto ticks = [](const FILETIME& time) {
        return (std::uint64_t{time.dwHighDateTime} << 32U) | std::uint64_t{time.dwLowDateTime};
    };
    // FILETIME counts 100 ns.
    return static_cast<double>(ticks(now) - ticks(creation)) / 10000.0;
#elif defined(__linux__)
    // The 22nd field of /proc/self/stat is the start in clock ticks since the
    // boot, on the clock that counts suspended time too; the name before it
    // is in parentheses and may hold spaces.
    std::ifstream file("/proc/self/stat");
    const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    const std::size_t name = text.rfind(')');
    if (name == std::string::npos) {
        return std::nullopt;
    }
    std::istringstream fields(text.substr(name + 1));
    std::string skipped;
    for (int field = 3; field < 22; ++field) {
        if (!(fields >> skipped)) {
            return std::nullopt;
        }
    }
    unsigned long long start = 0;
    const long perSecond = sysconf(_SC_CLK_TCK);
    timespec now{};
    if (!(fields >> start) || perSecond <= 0 || clock_gettime(CLOCK_BOOTTIME, &now) != 0) {
        return std::nullopt;
    }
    return static_cast<double>(now.tv_sec) * 1000.0 + static_cast<double>(now.tv_nsec) / 1e6 -
           static_cast<double>(start) * 1000.0 / static_cast<double>(perSecond);
#elif defined(__APPLE__)
    int query[] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid()};
    kinfo_proc info{};
    std::size_t size = sizeof(info);
    if (sysctl(query, 4, &info, &size, nullptr, 0) != 0) {
        return std::nullopt;
    }
    timeval now{};
    gettimeofday(&now, nullptr);
    const timeval& start = info.kp_proc.p_starttime;
    return static_cast<double>(now.tv_sec - start.tv_sec) * 1000.0 +
           static_cast<double>(now.tv_usec - start.tv_usec) / 1000.0;
#else
    return std::nullopt;
#endif
}

QString startLine(std::span<const StartStamp> stamps, bool fromProcess) {
    QStringList moments;
    for (const StartStamp& stamp : stamps) {
        moments.append(QStringLiteral("%1 %2 ms")
                           .arg(QString::fromLatin1(stamp.name.data(),
                                                    static_cast<qsizetype>(stamp.name.size())))
                           .arg(stamp.milliseconds, 0, 'f', 1));
    }
    return QStringLiteral("start: %1 (from %2)")
        .arg(moments.join(QStringLiteral(", ")),
             fromProcess ? QStringLiteral("the process") : QStringLiteral("main"));
}

void reportStartTimes(QQuickWindow* window) {
    // The first frame is swapped on the render thread: stamped there, printed
    // on the interface thread.
    auto frames = std::make_shared<QMetaObject::Connection>();
    *frames = QObject::connect(
        window, &QQuickWindow::frameSwapped, window,
        [window, frames] {
            if (!stampStart(StartPoint::FirstFrame)) {
                return;
            }
            QMetaObject::invokeMethod(
                window,
                [frames] {
                    QObject::disconnect(*frames);
                    print({StartPoint::Main, StartPoint::Application, StartPoint::Engine,
                           StartPoint::Loaded, StartPoint::FirstFrame});
                },
                Qt::QueuedConnection);
        },
        Qt::DirectConnection);

    // A start that restores the sound of the last session opens its
    // SoundFont on a worker while the window comes up. The worker stamps it
    // when the font is read; the interface hears of it only once its event
    // loop runs, after the first frame, and prints it then.
    auto* audio = window->findChild<AudioController*>();
    if (audio == nullptr || !audio->loadingSoundFont()) {
        return;
    }
    auto sound = std::make_shared<QMetaObject::Connection>();
    *sound =
        QObject::connect(audio, &AudioController::loadingSoundFontChanged, audio, [audio, sound] {
            if (audio->loadingSoundFont()) {
                return;
            }
            QObject::disconnect(*sound);
            // Loading counts the SFZ instruments too: a start that restores
            // only those reads no SoundFont, and has no moment to print.
            if (stamped(StartPoint::SoundRestored)) {
                print({StartPoint::SoundRestored});
            }
        });
}

} // namespace ghostnote::app
