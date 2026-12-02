// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/core/version.hpp>

#include "included_sound.hpp"
#include "score_document.hpp"
#include "start_times.hpp"
#include "startup.hpp"
#include "updates.hpp"
#include <QByteArray>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QLibraryInfo>
#include <QLocale>
#include <QNetworkProxyFactory>
#include <QQmlApplicationEngine>
#include <QQmlError>
#include <QQuickWindow>
#include <QSettings>
#include <QSize>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QTranslator>
#include <QUrl>
#include <QVariantMap>
#include <QtGlobal>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string_view>
#include <utility>

namespace {

using ghostnote::app::ScoreDocument;

bool hasArgument(int argc, char* argv[], const char* name) {
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], name) == 0) {
            return true;
        }
    }
    return false;
}

// The value of an option given as "--name value" or "--name=value". The
// language is read before the parser, whose help text it translates.
std::optional<QString> argumentValue(int argc, char* argv[], std::string_view name) {
    for (int i = 1; i < argc; ++i) {
        const std::string_view argument = argv[i];
        if (argument == name && i + 1 < argc) {
            return QString::fromLocal8Bit(argv[i + 1]);
        }
        if (argument.size() > name.size() && argument.starts_with(name) &&
            argument[name.size()] == '=') {
            return QString::fromLocal8Bit(argv[i] + name.size() + 1);
        }
    }
    return std::nullopt;
}

// Installs the translation of the UI for the language asked for, or else for
// the system's languages, falling back to English. English has a catalog of
// its own for plural forms ("1 measure"). Qt's own strings, such as the
// parser's help, come from Qt's catalogs when they are installed.
bool installTranslations(const std::optional<QString>& language, QTranslator& ghostnote,
                         QTranslator& qt) {
    const QString directory = QStringLiteral(":/i18n");
    QLocale locale;
    if (language) {
        if (!ghostnote.load(QStringLiteral("ghostnote_") + *language, directory)) {
            return false;
        }
        locale = QLocale(*language);
    } else if (!ghostnote.load(locale, QStringLiteral("ghostnote"), QStringLiteral("_"),
                               directory)) {
        static_cast<void>(ghostnote.load(QStringLiteral("ghostnote_en"), directory));
    }
    QCoreApplication::installTranslator(&ghostnote);
    if (qt.load(locale, QStringLiteral("qtbase"), QStringLiteral("_"),
                QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
        QCoreApplication::installTranslator(&qt);
    }
    return true;
}

} // namespace

int main(int argc, char* argv[]) {
    ghostnote::app::stampStart(ghostnote::app::StartPoint::Main);
    // Checks and screenshots render on the GUI thread, so that animations
    // advance with every frame whether or not the window is on a screen.
    if (hasArgument(argc, argv, "--smoke-test") || hasArgument(argc, argv, "--screenshot")) {
        qputenv("QSG_RENDER_LOOP", QByteArrayLiteral("basic"));
    }
    QGuiApplication app(argc, argv);
    ghostnote::app::stampStart(ghostnote::app::StartPoint::Application);
    QGuiApplication::setApplicationName(QStringLiteral("Ghostnote"));
    QGuiApplication::setOrganizationName(QStringLiteral("Ghost in the Groove"));
    QGuiApplication::setApplicationVersion(
        QString::fromUtf8(ghostnote::core::version().data(),
                          static_cast<qsizetype>(ghostnote::core::version().size())));
    // The app icon, drawn from its SVG by the build (ADR-0064), and the desktop
    // entry Linux desktops find it through.
    QIcon icon;
    for (const int size : {16, 24, 32, 48, 64, 128, 256}) {
        icon.addFile(QStringLiteral(":/icons/ghostnote-%1.png").arg(size), QSize(size, size));
    }
    QGuiApplication::setWindowIcon(icon);
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.ghost_in_the_groove.Ghostnote"));
    // The check for a newer Ghostnote goes through the system's proxy, if any (ADR-0192).
    QNetworkProxyFactory::setUseSystemConfiguration(true);

    const std::optional<QString> language = argumentValue(argc, argv, "--language");
    QTranslator ghostnoteTranslator;
    QTranslator qtTranslator;
    if (!installTranslations(language, ghostnoteTranslator, qtTranslator)) {
        std::fprintf(stderr, "ghostnote: no translation for language \"%s\"; try en or es\n",
                     language->toLocal8Bit().constData());
        return EXIT_FAILURE;
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QCoreApplication::translate("main", "Tablature and score editor"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(
        QStringLiteral("files"),
        QCoreApplication::translate("main", "Scores to open, each in a tab of its own."),
        QStringLiteral("[files...]"));
    const QCommandLineOption trackOption(
        QStringLiteral("track"),
        QCoreApplication::translate("main", "Show this track (from 1), or \"all\"."),
        QStringLiteral("track"));
    const QCommandLineOption viewOption(
        QStringLiteral("view"), QCoreApplication::translate("main", "Show notation, tab or both."),
        QStringLiteral("view"));
    const QCommandLineOption smokeTest(
        QStringLiteral("smoke-test"),
        QCoreApplication::translate("main", "Check the window and the file in every view, fail "
                                            "on any QML warning, and quit."));
    const QCommandLineOption screenshot(
        QStringLiteral("screenshot"),
        QCoreApplication::translate("main", "Save the window as an image once shown, and quit."),
        QStringLiteral("png"));
    const QCommandLineOption seekOption(
        QStringLiteral("seek"),
        QCoreApplication::translate("main", "Move the playback cursor to this many seconds."),
        QStringLiteral("seconds"));
    const QCommandLineOption playOption(
        QStringLiteral("play"),
        QCoreApplication::translate("main", "Start playback once the song is shown."));
    const QCommandLineOption holdOption(
        QStringLiteral("hold"),
        QCoreApplication::translate("main", "Once the window is ready, stay open this many "
                                            "seconds, then quit (for measuring)."),
        QStringLiteral("seconds"));
    const QCommandLineOption stopAfterOption(
        QStringLiteral("stop-after"),
        QCoreApplication::translate("main", "With --play, stop playback after this many seconds, "
                                            "then hold (for measuring)."),
        QStringLiteral("seconds"));
    const QCommandLineOption typeNotesOption(
        QStringLiteral("type-notes"),
        QCoreApplication::translate("main",
                                    "Once the window is ready, type this many frets at the caret, "
                                    "timing each to the frame that shows it (for measuring)."),
        QStringLiteral("count"));
    const QCommandLineOption cyclesOption(
        QStringLiteral("cycles"),
        QCoreApplication::translate("main",
                                    "Open the files named in turn this many times, each time "
                                    "editing it, showing every view, undoing and closing it "
                                    "(for measuring)."),
        QStringLiteral("count"));
    const QCommandLineOption minimisedOption(
        QStringLiteral("minimised"),
        QCoreApplication::translate("main",
                                    "Minimise the window once it is ready (for measuring)."));
    const QCommandLineOption settingsOption(
        QStringLiteral("settings"),
        QCoreApplication::translate("main",
                                    "Keep the settings in this folder instead of the system's, "
                                    "also while checking, so that the app starts as a person's "
                                    "does and restores the sound (for measuring)."),
        QStringLiteral("folder"));
    const QCommandLineOption tunerOption(
        QStringLiteral("tuner"), QCoreApplication::translate("main", "Open the tuner at start."));
    const QCommandLineOption lowerPanelOption(
        QStringLiteral("lower-panel"),
        QCoreApplication::translate("main", "Open the lower panel, the piano roll, at start."));
    const QCommandLineOption songPaneOption(
        QStringLiteral("song-pane"),
        QCoreApplication::translate("main", "Open the song and tracks panel at start."));
    const QCommandLineOption measureOption(
        QStringLiteral("measure"),
        QCoreApplication::translate("main", "Open the caret's measure at start."));
    const QCommandLineOption lyricsOption(
        QStringLiteral("lyrics"),
        QCoreApplication::translate("main", "Open the lyrics of the caret's staff at start."));
    const QCommandLineOption mixOption(
        QStringLiteral("mix"),
        QCoreApplication::translate("main",
                                    "Open the volume and pan of the caret's beat at start."));
    const QCommandLineOption layoutSettingsOption(
        QStringLiteral("layout-settings"),
        QCoreApplication::translate("main", "Open the song's layout settings at start."));
    const QCommandLineOption tuningOption(
        QStringLiteral("tuning"),
        QCoreApplication::translate("main",
                                    "Open the first track's tuning in the song panel at start."));
    const QCommandLineOption holdStillOption(
        QStringLiteral("hold-still"),
        QCoreApplication::translate("main",
                                    "With --smoke-test, edit a new song above the caret and check "
                                    "that the caret holds still on screen."));
    const QCommandLineOption followOption(
        QStringLiteral("follow"),
        QCoreApplication::translate("main",
                                    "With --smoke-test, move playback through a new song as it "
                                    "plays and check that the view follows it."));
    const QCommandLineOption updatesFromOption(
        QStringLiteral("updates-from"),
        QCoreApplication::translate("main",
                                    "With --smoke-test, check for updates against GitHub's answers "
                                    "saved in this folder and check what the window tells."),
        QStringLiteral("folder"));
    const QCommandLineOption effectsOption(
        QStringLiteral("effects"),
        QCoreApplication::translate("main", "Open the note effects panel at the caret at start."));
    const QCommandLineOption commandsOption(
        QStringLiteral("commands"),
        QCoreApplication::translate("main", "Open the command palette at start."));
    const QCommandLineOption continuousOption(
        QStringLiteral("continuous"),
        QCoreApplication::translate("main", "Show the score as one continuous scroll."));
    const QCommandLineOption everyViewOption(
        QStringLiteral("every-view"),
        QCoreApplication::translate("main",
                                    "Show the tracks shown as notation, tablature and both, on "
                                    "pages and as one continuous scroll, one after the other "
                                    "(for measuring)."));
    const QCommandLineOption menuOption(
        QStringLiteral("menu"),
        QCoreApplication::translate(
            "main", "Open a menu at start: file, edit, view, layout, sound or help."),
        QStringLiteral("menu"));
    const QCommandLineOption sizeOption(
        QStringLiteral("size"),
        QCoreApplication::translate("main", "Open the window at this size, as WIDTHxHEIGHT."),
        QStringLiteral("size"));
    const QCommandLineOption languageOption(
        QStringLiteral("language"),
        QCoreApplication::translate("main", "Show the interface in this language (en, es)."),
        QStringLiteral("language"));
    const QCommandLineOption soundFontOption(
        QStringLiteral("soundfont"),
        QCoreApplication::translate("main", "Play through this SoundFont (SF2 or SF3)."),
        QStringLiteral("file"));
    const QCommandLineOption includedSoundFontOption(
        QStringLiteral("included-soundfont"),
        QCoreApplication::translate("main",
                                    "Play through the SoundFont that comes with Ghostnote."));
    const QCommandLineOption includedGuitarSfzOption(
        QStringLiteral("included-guitar-sfz"),
        QCoreApplication::translate("main",
                                    "Play the guitars through the SFZ instrument that comes with "
                                    "Ghostnote."));
    const QCommandLineOption guitarSfzOption(
        QStringLiteral("guitar-sfz"),
        QCoreApplication::translate("main", "Play the guitars through this SFZ instrument."),
        QStringLiteral("file"));
    const QCommandLineOption bassSfzOption(
        QStringLiteral("bass-sfz"),
        QCoreApplication::translate("main", "Play the basses through this SFZ instrument."),
        QStringLiteral("file"));
    const QCommandLineOption recoveryFolderOption(
        QStringLiteral("recovery-folder"),
        QCoreApplication::translate("main", "Keep the copies of unsaved songs in this folder. With "
                                            "--smoke-test, recover the copy a crash left there."),
        QStringLiteral("folder"));
    const QCommandLineOption crashOption(
        QStringLiteral("crash-after-recovery-copy"),
        QCoreApplication::translate("main",
                                    "With --smoke-test, edit a new song and quit as a crash "
                                    "would once its copy is written."));
    const QCommandLineOption windowStateOption(
        QStringLiteral("window-state"),
        QCoreApplication::translate("main",
                                    "Keep the window's place, size, panels, zoom, page and view "
                                    "in this file instead of the settings, also with "
                                    "--smoke-test."),
        QStringLiteral("file"));
    parser.addOptions({trackOption,
                       viewOption,
                       seekOption,
                       playOption,
                       holdOption,
                       smokeTest,
                       screenshot,
                       tunerOption,
                       songPaneOption,
                       lowerPanelOption,
                       measureOption,
                       lyricsOption,
                       mixOption,
                       effectsOption,
                       commandsOption,
                       tuningOption,
                       continuousOption,
                       everyViewOption,
                       menuOption,
                       sizeOption,
                       languageOption,
                       soundFontOption,
                       includedSoundFontOption,
                       guitarSfzOption,
                       includedGuitarSfzOption,
                       bassSfzOption,
                       recoveryFolderOption,
                       crashOption,
                       windowStateOption});
    parser.addOption(layoutSettingsOption);
    parser.addOption(holdStillOption);
    parser.addOption(followOption);
    parser.addOption(updatesFromOption);
    parser.addOptions(
        {stopAfterOption, typeNotesOption, cyclesOption, minimisedOption, settingsOption});
    parser.process(app);

    // Settings of their own, read and written as a person's are: before
    // anything reads them.
    const bool ownSettings = parser.isSet(settingsOption);
    if (ownSettings) {
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                           QDir::current().absoluteFilePath(parser.value(settingsOption)));
    }

    ghostnote::app::StartupOptions options;
    for (const QString& file : parser.positionalArguments()) {
        options.files.append(QUrl::fromLocalFile(QDir::current().absoluteFilePath(file)));
    }
    if (!options.files.isEmpty()) {
        options.file = options.files.front();
    }
    if (parser.isSet(trackOption)) {
        const QString track = parser.value(trackOption);
        bool number = false;
        const int index = track.toInt(&number);
        if (track == QStringLiteral("all")) {
            options.track = ScoreDocument::kAllTracks;
        } else if (number && index >= 1) {
            options.track = index - 1;
        } else {
            std::fprintf(stderr, "ghostnote: --track takes a track number from 1, or \"all\"\n");
            return EXIT_FAILURE;
        }
    }
    if (parser.isSet(viewOption)) {
        const QString view = parser.value(viewOption);
        if (view == QStringLiteral("notation")) {
            options.view = ScoreDocument::View::Standard;
        } else if (view == QStringLiteral("tab")) {
            options.view = ScoreDocument::View::Tablature;
        } else if (view == QStringLiteral("both")) {
            options.view = ScoreDocument::View::Both;
        } else {
            std::fprintf(stderr, "ghostnote: --view takes notation, tab or both\n");
            return EXIT_FAILURE;
        }
    }
    if (parser.isSet(seekOption)) {
        bool number = false;
        const double seconds = parser.value(seekOption).toDouble(&number);
        if (!number || seconds < 0.0) {
            std::fprintf(stderr, "ghostnote: --seek takes a number of seconds\n");
            return EXIT_FAILURE;
        }
        options.seek = seconds;
    }
    if (parser.isSet(holdOption)) {
        bool number = false;
        const double seconds = parser.value(holdOption).toDouble(&number);
        if (!number || seconds <= 0.0 || seconds > 3600.0) {
            std::fprintf(stderr, "ghostnote: --hold takes a number of seconds, up to 3600\n");
            return EXIT_FAILURE;
        }
        options.hold = seconds;
    }
    options.play = parser.isSet(playOption);
    if (parser.isSet(stopAfterOption)) {
        bool number = false;
        const double seconds = parser.value(stopAfterOption).toDouble(&number);
        if (!number || seconds <= 0.0 || seconds > 3600.0 || !options.play) {
            std::fprintf(stderr, "ghostnote: --stop-after takes a number of seconds, up to 3600, "
                                 "with --play\n");
            return EXIT_FAILURE;
        }
        options.stopAfter = seconds;
    }
    for (const auto& [option, count] : {std::pair{&typeNotesOption, &options.typeNotes},
                                        std::pair{&cyclesOption, &options.cycles}}) {
        if (parser.isSet(*option)) {
            bool number = false;
            *count = parser.value(*option).toInt(&number);
            if (!number || *count < 1 || *count > 10000) {
                std::fprintf(stderr, "ghostnote: --%s takes a count from 1 to 10000\n",
                             qPrintable(option->names().front()));
                return EXIT_FAILURE;
            }
        }
    }
    if (options.cycles > 0) {
        // The cycles open the files themselves, one at a time.
        if (options.files.isEmpty()) {
            std::fprintf(stderr, "ghostnote: --cycles needs the files to open\n");
            return EXIT_FAILURE;
        }
        options.cycleFiles = std::exchange(options.files, {});
        options.file = QUrl();
    }
    options.minimised = parser.isSet(minimisedOption);
    if (parser.isSet(soundFontOption)) {
        options.soundFont = QDir::current().absoluteFilePath(parser.value(soundFontOption));
    }
    if (parser.isSet(includedSoundFontOption)) {
        options.soundFont =
            ghostnote::app::includedSoundFont(QCoreApplication::applicationDirPath());
        if (options.soundFont.isEmpty()) {
            std::fprintf(stderr, "ghostnote: no SoundFont comes with this build of Ghostnote\n");
            return EXIT_FAILURE;
        }
    }
    if (parser.isSet(guitarSfzOption)) {
        options.guitarSfz = QDir::current().absoluteFilePath(parser.value(guitarSfzOption));
    }
    if (parser.isSet(includedGuitarSfzOption)) {
        options.guitarSfz =
            ghostnote::app::includedGuitarSfz(QCoreApplication::applicationDirPath());
        if (options.guitarSfz.isEmpty()) {
            std::fprintf(
                stderr, "ghostnote: no guitar SFZ instrument comes with this build of Ghostnote\n");
            return EXIT_FAILURE;
        }
    }
    if (parser.isSet(bassSfzOption)) {
        options.bassSfz = QDir::current().absoluteFilePath(parser.value(bassSfzOption));
    }
    if (parser.isSet(recoveryFolderOption)) {
        options.recoveryFolder =
            QDir::current().absoluteFilePath(parser.value(recoveryFolderOption));
    }
    options.crashAfterRecoveryCopy = parser.isSet(crashOption);
    if (parser.isSet(windowStateOption)) {
        options.windowState = QDir::current().absoluteFilePath(parser.value(windowStateOption));
    }
    if (parser.isSet(sizeOption)) {
        const QStringList parts = parser.value(sizeOption).split(QLatin1Char('x'));
        bool width = false;
        bool height = false;
        QSize size;
        if (parts.size() == 2) {
            size = QSize(parts.front().toInt(&width), parts.back().toInt(&height));
        }
        if (!width || !height || size.width() <= 0 || size.height() <= 0) {
            std::fprintf(stderr, "ghostnote: --size takes a width and a height, as 1280x860\n");
            return EXIT_FAILURE;
        }
        options.size = size;
    }
    options.continuous = parser.isSet(continuousOption);
    options.lowerPanel = parser.isSet(lowerPanelOption);
    options.everyView = parser.isSet(everyViewOption);
    options.smokeTest = parser.isSet(smokeTest);
    options.effects = parser.isSet(effectsOption);
    options.commands = parser.isSet(commandsOption);
    options.holdStill = parser.isSet(holdStillOption);
    options.follow = parser.isSet(followOption);
    if (parser.isSet(updatesFromOption)) {
        options.updatesFrom = QDir::current().absoluteFilePath(parser.value(updatesFromOption));
    }
    options.menu = parser.value(menuOption);
    if (!options.menu.isEmpty() &&
        !QStringList{QStringLiteral("file"), QStringLiteral("edit"), QStringLiteral("view"),
                     QStringLiteral("layout"), QStringLiteral("sound"), QStringLiteral("help")}
             .contains(options.menu)) {
        std::fprintf(stderr, "ghostnote: --menu takes file, edit, view, layout, sound or help\n");
        return EXIT_FAILURE;
    }
    options.tuner = parser.isSet(tunerOption);
    options.screenshot = parser.value(screenshot);
    const bool checking = options.smokeTest || !options.screenshot.isEmpty() ||
                          options.hold.has_value() || options.typeNotes > 0 || options.cycles > 0;
    if (checking) {
        // The catalog the UI is shown with, which app.smoke_spanish checks.
        std::printf("ui language: %s\n", qPrintable(ghostnoteTranslator.language()));
    }
    if (checking && ownSettings) {
        // A check never asks the network for a newer Ghostnote.
        QSettings().setValue(ghostnote::app::Updates::checkAtStartKey(), false);
    }

    // The music font for the UI's music symbols.
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Bravura.otf"));

    // Where unsaved songs are copied while the app runs (ADR-0106). Checks
    // use a folder of their own, unless one is named, and leave the copies of
    // the person using the app alone. Declared before the engine, so that it
    // outlives the window.
    std::optional<QTemporaryDir> checkRecovery;
    QString recoveryFolder = options.recoveryFolder;
    if (recoveryFolder.isEmpty() && checking) {
        checkRecovery.emplace();
        recoveryFolder = checkRecovery->path();
    } else if (recoveryFolder.isEmpty()) {
        recoveryFolder =
            QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                .filePath(QStringLiteral("recovery"));
    }

    QQmlApplicationEngine engine;
    bool qmlWarnings = false;
    QObject::connect(
        &engine, &QQmlEngine::warnings, &app, [&qmlWarnings](const QList<QQmlError>& warnings) {
            for (const auto& warning : warnings) {
                std::fprintf(stderr, "qml: %s\n", warning.toString().toLocal8Bit().constData());
            }
            qmlWarnings = qmlWarnings || !warnings.isEmpty();
        });
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(EXIT_FAILURE); }, Qt::QueuedConnection);

    engine.setInitialProperties(
        {{QStringLiteral("initialFiles"), QVariant::fromValue(options.files)},
         {QStringLiteral("showTuner"), parser.isSet(tunerOption)},
         {QStringLiteral("showSongPane"), parser.isSet(songPaneOption)},
         {QStringLiteral("showMeasure"), parser.isSet(measureOption)},
         {QStringLiteral("showLyrics"), parser.isSet(lyricsOption)},
         {QStringLiteral("showMix"), parser.isSet(mixOption)},
         {QStringLiteral("showLayoutSettings"), parser.isSet(layoutSettingsOption)},
         {QStringLiteral("showEffects"), options.effects},
         {QStringLiteral("showCommands"), options.commands},
         {QStringLiteral("showMenu"), options.menu},
         {QStringLiteral("showTuning"), parser.isSet(tuningOption)},
         {QStringLiteral("initialSoundFont"), options.soundFont},
         {QStringLiteral("initialGuitarSfz"), options.guitarSfz},
         {QStringLiteral("initialBassSfz"), options.bassSfz},
         {QStringLiteral("recoveryFolder"), recoveryFolder},
         {QStringLiteral("windowStateFile"), options.windowState},
         // Checks leave the settings of the person using the app alone, and
         // keep settings of their own if they are given some.
         {QStringLiteral("rememberSettings"), !checking || ownSettings}});
    ghostnote::app::stampStart(ghostnote::app::StartPoint::Engine);
    engine.loadFromModule("Ghostnote.App", "Main");
    ghostnote::app::stampStart(ghostnote::app::StartPoint::Loaded);

    auto* window = engine.rootObjects().isEmpty()
                       ? nullptr
                       : qobject_cast<QQuickWindow*>(engine.rootObjects().front());
    if (window == nullptr || (checking && qmlWarnings)) {
        if (checking) {
            // Headless check used by CTest (app.smoke): the window must load cleanly.
            ghostnote::app::reportSmokeTest(false, QStringLiteral("the window did not load"));
        }
        return EXIT_FAILURE;
    }
    if (checking || options.track || options.view || options.seek || options.continuous ||
        options.everyView || options.size || options.play || options.lowerPanel) {
        auto* startup = new ghostnote::app::Startup(window, options, qmlWarnings);
        startup->start();
    }
    if (options.hold) {
        ghostnote::app::reportStartTimes(window);
    }
    return QGuiApplication::exec();
}
