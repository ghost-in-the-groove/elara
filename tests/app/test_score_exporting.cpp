// SPDX-License-Identifier: AGPL-3.0-or-later
// The song exported through the document, each export laid out or written on
// the export queue's worker (ADR-0107): as a PDF of the pages the score shows
// (ADR-0074), and as MusicXML and MIDI files that read back, each telling what
// its format left out. Each suggests the song's file with its own extension,
// writes the song as it was when asked for, and none changes the song.
#include <ghostnote/core/song.hpp>
#include <ghostnote/io/compression.hpp>
#include <ghostnote/io/midi.hpp>
#include <ghostnote/io/musicxml.hpp>
#include <ghostnote/notation/display_list.hpp>
#include <ghostnote/notation/font_outlines.hpp>
#include <ghostnote/notation/pdf.hpp>

#include "score_document.hpp"
#include "songs_to_edit.hpp"
#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QObject>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QUrl>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <filesystem>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

namespace {

using ghostnote::app::ScoreDocument;
using ghostnote::app::testing::kSongsToEdit;
using ghostnote::app::testing::SongToEdit;

template <typename Done>
bool settle(Done done) {
    QElapsedTimer clock;
    clock.start();
    while (!done() && clock.elapsed() < 30000) {
        QCoreApplication::processEvents();
    }
    return done();
}

std::filesystem::path pathOf(const QString& file) {
    return {file.toStdU16String()};
}

// The PDF the document exports of its song into `folder`, empty if the export
// failed or wrote nothing.
QByteArray exportedPdf(ScoreDocument& score, const QTemporaryDir& folder) {
    std::optional<bool> written;
    const auto connection =
        QObject::connect(&score, &ScoreDocument::exportFinished,
                         [&written](const QUrl& /*file*/, bool ok) { written = ok; });
    // ".pdf" is added.
    score.exportPdf(QUrl::fromLocalFile(folder.filePath(QStringLiteral("score"))));
    const bool finished = settle([&written] { return written.has_value(); });
    QObject::disconnect(connection);
    if (!finished || !*written) {
        return {};
    }
    QFile file(folder.filePath(QStringLiteral("score.pdf")));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// What the document reports of its exports: how many, and the details of the
// last, what its format left out.
struct Reports {
    int count = 0;
    QStringList last;

    explicit Reports(const ScoreDocument& score) {
        QObject::connect(&score, &ScoreDocument::report,
                         [this](const QString& /*message*/, const QStringList& details) {
                             ++count;
                             last = details;
                         });
    }
};

// What an export started by `start` told once it finished: the file and
// whether it was written, in the order the document told it, after the call
// returned. Empty if it never finished.
struct Finished {
    std::optional<bool> written;
    QUrl file;
    QStringList told; // "report", "failed" and "finished", in order
};

template <typename Start>
Finished exported(ScoreDocument& score, Start start) {
    Finished finished;
    const auto onReport =
        QObject::connect(&score, &ScoreDocument::report,
                         [&finished](const QString& /*message*/, const QStringList& /*details*/) {
                             finished.told.append(QStringLiteral("report"));
                         });
    const auto onFailed =
        QObject::connect(&score, &ScoreDocument::editFailed, [&finished](const QString&) {
            finished.told.append(QStringLiteral("failed"));
        });
    const auto onFinished = QObject::connect(&score, &ScoreDocument::exportFinished,
                                             [&finished](const QUrl& file, bool written) {
                                                 finished.told.append(QStringLiteral("finished"));
                                                 finished.file = file;
                                                 finished.written = written;
                                             });
    start();
    // Nothing is told before the call returns: the work is on a worker.
    const bool toldDuringCall = !finished.told.isEmpty();
    settle([&finished] { return finished.written.has_value(); });
    QObject::disconnect(onReport);
    QObject::disconnect(onFailed);
    QObject::disconnect(onFinished);
    if (toldDuringCall) {
        finished.told.prepend(QStringLiteral("told during the call"));
    }
    return finished;
}

} // namespace

TEST_CASE("exporting: a PDF is a whole document with the pages the score shows") {
    const char* source = GENERATE(from_range(kSongsToEdit));
    INFO(source);
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    SongToEdit song(source);

    const QByteArray pdf = exportedPdf(song.score, folder);
    REQUIRE_FALSE(pdf.isEmpty());
    CHECK(pdf.startsWith("%PDF-1.7\n"));
    CHECK(pdf.endsWith("%%EOF\n"));
    CHECK(pdf.count("/Type /Page ") == song.score.pageCount());
    CHECK(song.unchanged());
}

TEST_CASE("exporting: a PDF of a song several pages long has each of them") {
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    SongToEdit song("new");
    song.score.setMeasureCount(128);
    REQUIRE(song.laidOut());
    REQUIRE(song.score.pageCount() > 1);

    const QByteArray pdf = exportedPdf(song.score, folder);
    REQUIRE_FALSE(pdf.isEmpty());
    CHECK(pdf.count("/Type /Page ") == song.score.pageCount());
}

TEST_CASE("exporting: a PDF holds the very pages the score shows") {
    // ADR-0171: the export lays the song out again, on a worker, and must lay
    // it out as the view did: at the staff space fitted to the staves shown,
    // the same systems on each page. So it writes the PDF the pages on screen
    // make, byte for byte: for one track and for every track at once, after
    // an edit the view laid out again in part, and in another view.
    const auto outlines = ghostnote::notation::FontOutlines::fromFile(
        std::filesystem::path(GHOSTNOTE_FONT_DIR) / "Bravura.otf");
    REQUIRE(outlines);
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    SongToEdit song("band.gp");
    ScoreDocument& score = song.score;
    const auto shown = [&score, &outlines] {
        std::vector<ghostnote::notation::DisplayList> pages;
        for (int i = 0; i < score.pageCount(); ++i) {
            pages.push_back(*score.page(i));
        }
        return QByteArray::fromStdString(
            ghostnote::notation::toPdf(pages, *outlines,
                                       {.staffSpace = score.staffSpace() * 72.0 / 25.4,
                                        .title = score.song()->info().title,
                                        .compress = ghostnote::io::zlibCompress}));
    };
    CHECK(exportedPdf(score, folder) == shown());

    // Enough tracks at once for smaller staves.
    for (int i = 0; i < 4; ++i) {
        score.addTrack(QStringLiteral("electric-guitar"));
    }
    score.setTrack(ScoreDocument::kAllTracks);
    REQUIRE(song.laidOut());
    REQUIRE(score.staffSpace() < 1.75);
    CHECK(exportedPdf(score, folder) == shown());

    score.setTempoFrom(2, 90);
    REQUIRE(song.laidOut());
    CHECK(exportedPdf(score, folder) == shown());

    score.setView(ScoreDocument::View::Standard);
    REQUIRE(song.laidOut());
    CHECK(exportedPdf(score, folder) == shown());
}

TEST_CASE("exporting: a PDF of a song on Letter paper has Letter pages") {
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    SongToEdit song("new");
    REQUIRE(song.score.setLayoutSettings(
        {{QStringLiteral("paperWidth"), 215.9}, {QStringLiteral("paperHeight"), 279.4}}));
    REQUIRE(song.laidOut());

    const QByteArray pdf = exportedPdf(song.score, folder);
    REQUIRE_FALSE(pdf.isEmpty());
    // 8.5 by 11 inches, in points.
    CHECK(pdf.count("/MediaBox [0 0 612 792]") == song.score.pageCount());
}

TEST_CASE("exporting: MusicXML and MIDI read back, each telling what its format left out") {
    const char* source = GENERATE(from_range(kSongsToEdit));
    INFO(source);
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    SongToEdit song(source);
    ScoreDocument& score = song.score;
    const Reports reports(score);

    // ".musicxml" and ".mid" are added. Each is written on a worker, like the
    // PDF (ADR-0107): the report, then exportFinished(), once it is on the
    // disk.
    const Finished xmlDone = exported(score, [&] {
        score.exportMusicXml(QUrl::fromLocalFile(folder.filePath(QStringLiteral("xml"))));
    });
    CHECK(xmlDone.told == QStringList{QStringLiteral("report"), QStringLiteral("finished")});
    REQUIRE(xmlDone.written == true);
    CHECK(xmlDone.file == QUrl::fromLocalFile(folder.filePath(QStringLiteral("xml.musicxml"))));
    REQUIRE(reports.count == 1);
    const QStringList xmlLeftOut = reports.last;
    const Finished midiDone = exported(score, [&] {
        score.exportMidi(QUrl::fromLocalFile(folder.filePath(QStringLiteral("midi"))));
    });
    CHECK(midiDone.told == QStringList{QStringLiteral("report"), QStringLiteral("finished")});
    REQUIRE(midiDone.written == true);
    CHECK(midiDone.file == QUrl::fromLocalFile(folder.filePath(QStringLiteral("midi.mid"))));
    REQUIRE(reports.count == 2);
    const QStringList midiLeftOut = reports.last;

    const auto xml =
        ghostnote::io::importMusicXmlFile(pathOf(folder.filePath(QStringLiteral("xml.musicxml"))));
    const auto midi =
        ghostnote::io::importMidiFile(pathOf(folder.filePath(QStringLiteral("midi.mid"))));
    REQUIRE(xml);
    REQUIRE(midi);
    CHECK(xml->song.trackCount() == score.song()->trackCount());
    CHECK(song.unchanged());

    // What each format leaves out of a GP4 file of four tracks.
    if (std::string_view(source) == "quartet.gp4") {
        CHECK(xml->song.trackCount() == 4);
        CHECK(xmlLeftOut.size() == 4);
        CHECK_FALSE(midiLeftOut.isEmpty());
    }
}

TEST_CASE("exporting: MusicXML and MIDI hold the song as it was asked for, while edits go on") {
    // The worker writes the song shown when the export was asked for, shared
    // rather than copied: an edit made while it is written is not in the file.
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    SongToEdit song("band.gp");
    ScoreDocument& score = song.score;
    const ghostnote::core::Song asked = *score.song();
    const QString xml = folder.filePath(QStringLiteral("band.musicxml"));
    const QString mxl = folder.filePath(QStringLiteral("band.mxl"));
    const QString mid = folder.filePath(QStringLiteral("band.mid"));
    const auto read = [](const QString& path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };

    const Finished xmlDone = exported(score, [&] {
        score.exportMusicXml(QUrl::fromLocalFile(xml));
        score.setSongTitle(QStringLiteral("Edited while written"));
    });
    REQUIRE(xmlDone.written == true);
    CHECK(read(xml) == QByteArray::fromStdString(ghostnote::io::exportMusicXml(asked).data));
    REQUIRE(score.canUndo());
    score.undo();

    const Finished mxlDone = exported(score, [&] {
        score.exportMusicXml(QUrl::fromLocalFile(mxl));
        score.addTrack(QStringLiteral("electric-guitar"));
    });
    REQUIRE(mxlDone.written == true);
    const auto mxlBack = ghostnote::io::importMusicXmlFile(pathOf(mxl));
    REQUIRE(mxlBack);
    CHECK(mxlBack->song.trackCount() == asked.trackCount());
    score.undo();

    const Finished midDone = exported(score, [&] {
        score.exportMidi(QUrl::fromLocalFile(mid));
        score.setTempoFrom(0, 77);
    });
    REQUIRE(midDone.written == true);
    CHECK(read(mid) == QByteArray::fromStdString(ghostnote::io::exportMidi(asked).data));
    score.undo();

    // A channel a string (ADR-0258).
    const QString strings = folder.filePath(QStringLiteral("band-strings.mid"));
    const Finished stringsDone = exported(score, [&] {
        score.exportMidi(QUrl::fromLocalFile(strings), true);
        score.setTempoFrom(0, 77);
    });
    REQUIRE(stringsDone.written == true);
    CHECK(read(strings) == QByteArray::fromStdString(
                               ghostnote::io::exportMidi(asked, {.stringChannels = true}).data));
    CHECK(read(strings) != read(mid));
    score.undo();
    REQUIRE(song.laidOut());
    CHECK(*score.song() == asked);
}

TEST_CASE("exporting: an export that cannot be written says why, then that it finished") {
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    SongToEdit song("new");
    ScoreDocument& score = song.score;
    // A folder that does not exist.
    const QUrl missing = QUrl::fromLocalFile(folder.filePath(QStringLiteral("missing/song")));
    const QUrl missingMxl =
        QUrl::fromLocalFile(folder.filePath(QStringLiteral("missing/song.mxl")));
    const auto failsThenFinishes = [&score](const std::function<void()>& start) {
        const Finished done = exported(score, start);
        CHECK(done.told == QStringList{QStringLiteral("failed"), QStringLiteral("finished")});
        CHECK(done.written == false);
    };
    failsThenFinishes([&] { score.exportMusicXml(missingMxl); });
    failsThenFinishes([&] { score.exportMusicXml(missing); });
    failsThenFinishes([&] { score.exportMidi(missing); });
    failsThenFinishes([&] { score.exportPdf(missing); });
    CHECK(QDir(folder.path()).entryList(QDir::NoDotAndDotDot | QDir::AllEntries).isEmpty());
    CHECK(song.unchanged());
}

TEST_CASE("exporting: without a song, an export says so once the call has returned") {
    const QTemporaryDir folder;
    REQUIRE(folder.isValid());
    ScoreDocument score;
    REQUIRE(score.song() == nullptr);
    const QUrl file = QUrl::fromLocalFile(folder.filePath(QStringLiteral("nothing")));
    const auto failsThenFinishes = [&score](const std::function<void()>& start) {
        const Finished done = exported(score, start);
        CHECK(done.told == QStringList{QStringLiteral("failed"), QStringLiteral("finished")});
        CHECK(done.written == false);
    };
    failsThenFinishes([&] { score.exportMusicXml(file); });
    failsThenFinishes([&] { score.exportMidi(file); });
    failsThenFinishes([&] { score.exportPdf(file); });
    CHECK(QDir(folder.path()).entryList(QDir::NoDotAndDotDot | QDir::AllEntries).isEmpty());
}

TEST_CASE("exporting: each export suggests the song's file with its own extension") {
    const char* source = GENERATE(from_range(kSongsToEdit));
    INFO(source);
    SongToEdit song(source);
    ScoreDocument& score = song.score;
    // Beside the song's file, named after it; a song without a file is named
    // after its title, without what no file name may hold, in the documents.
    QDir folder;
    QString name;
    if (score.source().isLocalFile()) {
        const QFileInfo file(score.source().toLocalFile());
        folder = file.dir();
        name = file.completeBaseName();
    } else {
        score.setSongTitle(QStringLiteral("Riff: take 2"));
        folder.setPath(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
        name = QStringLiteral("Riff- take 2");
    }

    for (const QString& extension :
         {QStringLiteral("pdf"), QStringLiteral("musicxml"), QStringLiteral("mid")}) {
        INFO(extension.toStdString());
        const QFileInfo suggested(score.exportFile(extension).toLocalFile());
        CHECK(suggested.dir().path().toStdString() == folder.path().toStdString());
        CHECK(suggested.fileName().toStdString() ==
              (name + QLatin1Char('.') + extension).toStdString());
    }
}
