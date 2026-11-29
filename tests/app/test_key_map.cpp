// SPDX-License-Identifier: AGPL-3.0-or-later
// The keys of the window's commands, as they come and as the player chose
// them (ADR-0202).
#include "key_map.hpp"
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariantMap>
#include <catch2/catch_test_macros.hpp>

#include <utility>

using elara::app::KeyMap;

TEST_CASE("key map: every key of the defaults runs one command and none types") {
    const KeyMap keys;
    QSet<QString> taken;
    for (const QString& command : KeyMap::defaultCommands()) {
        INFO(command.toStdString());
        const QStringList defaults = KeyMap::defaultKeys(command);
        CHECK_FALSE(defaults.isEmpty());
        CHECK(keys.isDefault(command));
        CHECK(keys.keys(command) == defaults);
        for (const QString& key : defaults) {
            INFO(key.toStdString());
            CHECK_FALSE(taken.contains(key));
            taken.insert(key);
            CHECK(keys.refusal(key).isEmpty());
            CHECK(keys.owner(key) == command);
        }
    }
    const QStringList commands = KeyMap::defaultCommands();
    CHECK(QSet<QString>(commands.begin(), commands.end()).size() == commands.size());
    // The keys the menus showed before they could be chosen come first, on
    // every platform; its standard keys after them.
    for (const auto& [command, shown] :
         {std::pair{"file.open", "Ctrl+O"}, std::pair{"file.close", "Ctrl+W"},
          std::pair{"file.saveAs", "Ctrl+Shift+S"}, std::pair{"edit.redo", "Ctrl+Y"},
          std::pair{"view.zoomIn", "Ctrl++"}, std::pair{"view.nextSong", "Ctrl+Tab"},
          std::pair{"help.findCommand", "Ctrl+E"}}) {
        INFO(command);
        CHECK(keys.keys(QString::fromLatin1(command)).front() == QString::fromLatin1(shown));
    }
    // Shift and Tab arrive as Backtab, and are written as pressed.
    CHECK(keys.keys(QStringLiteral("view.previousSong")).front() ==
          QStringLiteral("Ctrl+Shift+Backtab"));
    CHECK(keys.labels().value(QStringLiteral("view.previousSong")).toString() ==
          keys.label(QStringLiteral("Ctrl+Shift+Tab")));
    CHECK(keys.portable(Qt::Key_Backtab, Qt::ControlModifier | Qt::ShiftModifier) ==
          QStringLiteral("Ctrl+Shift+Backtab"));
    CHECK(keys.keys(QStringLiteral("edit.chord")) == QStringList{QStringLiteral("Ctrl+K")});
    CHECK(keys.keys(QStringLiteral("sound.play")) == QStringList{QStringLiteral("Space")});
    CHECK(keys.labels().value(QStringLiteral("edit.chord")).toString() ==
          keys.label(QStringLiteral("Ctrl+K")));
    // Return is also the keypad's Enter.
    CHECK(keys.sequences().value(QStringLiteral("layout.systemBreak")).toStringList() ==
          QStringList{QStringLiteral("Ctrl+Return"), QStringLiteral("Ctrl+Enter")});
    CHECK(keys.keys(QStringLiteral("no.such.command")).isEmpty());
    CHECK_FALSE(keys.anyChosen());
}

TEST_CASE("key map: keys that type or move in the score are refused") {
    const KeyMap keys;
    for (const char* key : {"H",
                            "Shift+H",
                            "1",
                            "Shift+1",
                            "Left",
                            "Shift+Right",
                            "Del",
                            "Return",
                            "Esc",
                            "Tab",
                            "PgDown",
                            "Ctrl+Left",
                            "Ctrl+Up",
                            "Alt+2",
                            "Alt+Down",
                            "Ctrl+3",
                            "Ctrl+Del",
                            "Shift+Ctrl+Right",
                            "Shift+Alt+Up",
                            ""}) {
        INFO(key);
        CHECK_FALSE(keys.refusal(QString::fromLatin1(key)).isEmpty());
    }
    for (const char* key : {"Ctrl+H", "Alt+H", "Ctrl+Shift+9", "F5", "Shift+F5", "Space", "End",
                            "Ctrl+8", "Ctrl+Tab"}) {
        INFO(key);
        CHECK(keys.refusal(QString::fromLatin1(key)).isEmpty());
    }
    // Two keys one after the other are not one key.
    CHECK_FALSE(keys.refusal(QStringLiteral("Ctrl+K, Ctrl+C")).isEmpty());
}

TEST_CASE("key map: a tooltip names the keys when there are some") {
    const KeyMap keys;
    CHECK(keys.tip(QStringLiteral("Close song"), QString()) == QStringLiteral("Close song"));
    CHECK(keys.tip(QStringLiteral("Close song"), QStringLiteral("Ctrl+W")) ==
          QStringLiteral("Close song (Ctrl+W)"));
    // Shift with Tab is written as the keys pressed, not as Backtab.
    CHECK(keys.label(QStringLiteral("Ctrl+Shift+Backtab")) ==
          keys.label(QStringLiteral("Ctrl+Shift+Tab")));
}

TEST_CASE("key map: a key event pressed one key, Enter as Return and the keypad as what it types") {
    const KeyMap keys;
    CHECK(keys.portable(Qt::Key_K, Qt::ControlModifier) == QStringLiteral("Ctrl+K"));
    CHECK(keys.portable(Qt::Key_5, Qt::ControlModifier | Qt::KeypadModifier) ==
          QStringLiteral("Ctrl+5"));
    CHECK(keys.portable(Qt::Key_Enter, Qt::ControlModifier) == QStringLiteral("Ctrl+Return"));
    CHECK(keys.portable(Qt::Key_F7, Qt::NoModifier) == QStringLiteral("F7"));
    CHECK(keys.portable(Qt::Key_Control, Qt::ControlModifier).isEmpty());
    CHECK(keys.portable(Qt::Key_Shift, Qt::ShiftModifier).isEmpty());
}

TEST_CASE("key map: a key given to another command leaves the one that had it") {
    KeyMap keys;
    int changes = 0;
    QObject::connect(&keys, &KeyMap::changed, [&changes] { ++changes; });
    keys.addKey(QStringLiteral("edit.chord"), QStringLiteral("Ctrl+M"));
    CHECK(changes == 1);
    CHECK(keys.keys(QStringLiteral("edit.chord")) ==
          QStringList({QStringLiteral("Ctrl+K"), QStringLiteral("Ctrl+M")}));
    CHECK(keys.keys(QStringLiteral("edit.measure")).isEmpty());
    CHECK(keys.owner(QStringLiteral("Ctrl+M")) == QStringLiteral("edit.chord"));
    CHECK_FALSE(keys.isDefault(QStringLiteral("edit.chord")));
    CHECK_FALSE(keys.isDefault(QStringLiteral("edit.measure")));
    CHECK(keys.labels().value(QStringLiteral("edit.measure")).toString().isEmpty());
    CHECK(keys.sequences().value(QStringLiteral("edit.measure")).toStringList().isEmpty());
    CHECK(keys.anyChosen());

    // A key that types is not given; one the command has changes nothing.
    keys.addKey(QStringLiteral("edit.chord"), QStringLiteral("K"));
    keys.addKey(QStringLiteral("edit.chord"), QStringLiteral("Ctrl+K"));
    CHECK(changes == 1);

    // A command without keys by default can have some.
    keys.addKey(QStringLiteral("edit.mix"), QStringLiteral("Ctrl+Shift+M"));
    CHECK(keys.keys(QStringLiteral("edit.mix")) == QStringList{QStringLiteral("Ctrl+Shift+M")});
    CHECK(keys.labels().value(QStringLiteral("edit.mix")).toString() ==
          keys.label(QStringLiteral("Ctrl+Shift+M")));

    // Restoring a command takes its keys back from where they went.
    keys.restore(QStringLiteral("edit.measure"));
    CHECK(keys.keys(QStringLiteral("edit.measure")) == QStringList{QStringLiteral("Ctrl+M")});
    CHECK(keys.isDefault(QStringLiteral("edit.chord")));
    keys.removeKey(QStringLiteral("sound.play"), QStringLiteral("Space"));
    CHECK(keys.keys(QStringLiteral("sound.play")).isEmpty());
    CHECK(keys.owner(QStringLiteral("Space")).isEmpty());
    keys.restoreAll();
    CHECK_FALSE(keys.anyChosen());
    CHECK(keys.keys(QStringLiteral("sound.play")) == QStringList{QStringLiteral("Space")});
    CHECK(keys.keys(QStringLiteral("edit.mix")).isEmpty());
}

TEST_CASE("key map: the keys chosen are kept for the next start while remembered") {
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString file = dir.filePath(QStringLiteral("keys.ini"));
    {
        // Not remembered: nothing is written.
        KeyMap keys;
        keys.setSettingsFile(file);
        keys.addKey(QStringLiteral("edit.text"), QStringLiteral("F6"));
    }
    {
        KeyMap keys;
        keys.setSettingsFile(file);
        keys.setRemember(true);
        CHECK(keys.isDefault(QStringLiteral("edit.text")));
        keys.addKey(QStringLiteral("edit.text"), QStringLiteral("F6"));
        keys.removeKey(QStringLiteral("sound.stop"), QStringLiteral("Home"));
        keys.addKey(QStringLiteral("edit.lyrics"), QStringLiteral("Ctrl+Shift+Return"));
    }
    KeyMap keys;
    keys.setSettingsFile(file);
    int changes = 0;
    QObject::connect(&keys, &KeyMap::changed, [&changes] { ++changes; });
    keys.setRemember(true);
    CHECK(changes == 1);
    CHECK(keys.keys(QStringLiteral("edit.text")) ==
          QStringList({QStringLiteral("Ctrl+T"), QStringLiteral("F6")}));
    CHECK(keys.keys(QStringLiteral("sound.stop")).isEmpty());
    CHECK(keys.owner(QStringLiteral("Ctrl+Shift+Return")) == QStringLiteral("edit.lyrics"));
    CHECK(keys.keys(QStringLiteral("layout.pageBreak")).isEmpty());
    CHECK(keys.isDefault(QStringLiteral("file.open")));
    keys.restoreAll();

    KeyMap again;
    again.setSettingsFile(file);
    again.setRemember(true);
    CHECK_FALSE(again.anyChosen());
}
