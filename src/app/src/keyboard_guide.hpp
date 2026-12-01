// SPDX-License-Identifier: AGPL-3.0-or-later
// The keyboard guide (Help ▸ Keyboard guide…, ADR-0205): how a song is moved
// through, typed and played from the keys, apart from QML so that the tests
// hold it to the keys the score keeps (KeyMap).
#pragma once

#include <QString>
#include <QStringList>

#include <vector>

namespace ghostnote::app {

/// A line of the keyboard guide: keys and what they do.
struct GuideLine {
    /// The keys as portable text ("Ctrl+Right"), each one that does it; with
    /// `through`, the first and the last of a run ("0" to "9"). Empty on a
    /// command's line.
    QStringList keys;
    /// Whether `keys` are the two ends of a run.
    bool through = false;
    /// The window's command whose keys the line shows as the player has them
    /// (KeyMap); empty on a line of the score's own keys.
    QString command;
    /// What they do, translated.
    QString what;
};

/// A part of the keyboard guide, under its title.
struct GuideSection {
    QString title;
    std::vector<GuideLine> lines;
    /// Whether the note effects follow, each with its key (CaretEditor).
    bool effects = false;
};

/// The keyboard guide, translated: moving through the score, writing notes,
/// durations and voices, note effects, and the window's commands most used
/// while typing.
[[nodiscard]] std::vector<GuideSection> keyboardGuide();

} // namespace ghostnote::app
