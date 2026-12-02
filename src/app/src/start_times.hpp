// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include <QString>

#include <optional>
#include <span>
#include <string_view>

class QQuickWindow;

namespace ghostnote::app {

/// The moments of the app's start that `--hold` reports (START-5): main
/// entered, the application made, the engine about to load the window, the
/// window loaded, its first frame shown, and the SoundFont the start
/// restores read on its worker. Every run stamps the first four and the
/// first SoundFont it reads, a read of the clock each; the first frame is
/// stamped under `--hold`. Nothing else is done with them unless asked.
enum class StartPoint { Main, Application, Engine, Loaded, FirstFrame, SoundRestored };

/// Stamps `point` the first time it is reached, from any thread; true then.
bool stampStart(StartPoint point) noexcept;

/// How long ago the system created this process, in milliseconds: on
/// Windows and macOS as finely as the system stamps a process's creation, on
/// Linux to its clock tick (10 ms); elsewhere unknown.
[[nodiscard]] std::optional<double> processAgeMilliseconds();

/// A moment of the start, in milliseconds.
struct StartStamp {
    std::string_view name;
    double milliseconds = 0.0;
};

/// "start: main 12.3 ms, application 80.1 ms (from the process)", or "(from
/// main)" where the process's creation is unknown.
[[nodiscard]] QString startLine(std::span<const StartStamp> stamps, bool fromProcess);

/// For `--hold`: prints the start's moments up to the first frame once it is
/// shown, then the sound restored at start once it is ready, if the window
/// is restoring one.
void reportStartTimes(QQuickWindow* window);

} // namespace ghostnote::app
