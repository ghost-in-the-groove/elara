// SPDX-License-Identifier: AGPL-3.0-or-later
// QML types whose classes live in elara_app_view, where the app tests reach
// them without a QML engine.
#pragma once

#include <QObject>
#include <QtQml/qqmlengine.h>
#include <QtQml/qqmlregistration.h>
#include <command_search.hpp>
#include <key_map.hpp>
#include <recent_scores.hpp>
#include <updates.hpp>
#include <window_state.hpp>

namespace elara::app {

/// CommandSearch, as `CommandSearch` in Elara.App (ADR-0135).
struct CommandSearchForeign {
    Q_GADGET
    QML_FOREIGN(CommandSearch)
    QML_NAMED_ELEMENT(CommandSearch)
};

/// KeyMap, as the singleton `KeyMap` in Elara.App (ADR-0202): one map of
/// keys for every window and dialog.
struct KeyMapForeign {
    Q_GADGET
    QML_FOREIGN(KeyMap)
    QML_NAMED_ELEMENT(KeyMap)
    QML_SINGLETON

public:
    static KeyMap* create(QQmlEngine*, QJSEngine*) { return new KeyMap; }
};

/// RecentScores, as `RecentScores` in Elara.App.
struct RecentScoresForeign {
    Q_GADGET
    QML_FOREIGN(RecentScores)
    QML_NAMED_ELEMENT(RecentScores)
};

/// Updates, as `Updates` in Elara.App (ADR-0192).
struct UpdatesForeign {
    Q_GADGET
    QML_FOREIGN(Updates)
    QML_NAMED_ELEMENT(Updates)
};

/// WindowState, as `WindowState` in Elara.App.
struct WindowStateForeign {
    Q_GADGET
    QML_FOREIGN(WindowState)
    QML_NAMED_ELEMENT(WindowState)
};

} // namespace elara::app
