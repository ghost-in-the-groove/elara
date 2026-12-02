// SPDX-License-Identifier: AGPL-3.0-or-later
#include <ghostnote/core/song.hpp>
#include <ghostnote/core/version.hpp>
#include <ghostnote/io/native_format.hpp>
#include <ghostnote/io/open.hpp>

#include "../temporary_path.hpp"
#include <catch2/catch_test_macros.hpp>
#include <miniz.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>

namespace {

const std::filesystem::path kCorpus = GHOSTNOTE_CORPUS_DIR;

// `song` in a native file as Ghostnote 99.0.0 would save it.
void saveAsNewer(const ghostnote::core::Song& song, const std::filesystem::path& path) {
    std::string json = ghostnote::io::songToJson(song);
    const std::string mine =
        std::format(R"("generator":"Ghostnote {}")", ghostnote::core::version());
    const std::size_t at = json.find(mine);
    REQUIRE(at != std::string::npos);
    json.replace(at, mine.size(), R"("generator":"Ghostnote 99.0.0")");
    mz_zip_archive zip{};
    REQUIRE(mz_zip_writer_init_heap(&zip, 0, 4096) != 0);
    const std::string_view mime = ghostnote::io::kNativeMimeType;
    REQUIRE(mz_zip_writer_add_mem(&zip, "mimetype", mime.data(), mime.size(), 0) != 0);
    REQUIRE(mz_zip_writer_add_mem(&zip, "song.json", json.data(), json.size(),
                                  static_cast<mz_uint>(MZ_DEFAULT_LEVEL)) != 0);
    void* buffer = nullptr;
    std::size_t size = 0;
    REQUIRE(mz_zip_writer_finalize_heap_archive(&zip, &buffer, &size) != 0);
    std::ofstream(path, std::ios::binary)
        .write(static_cast<const char*>(buffer), static_cast<std::streamsize>(size));
    mz_free(buffer);
    mz_zip_writer_end(&zip);
}

} // namespace

TEST_CASE("Open: every format by its extension", "[io]") {
    for (const char* file :
         {"gp/guitar-techniques.gp", "gp/duet.gpx", "gp/techniques.gp5", "gp/quartet.gp4",
          "gp/melody.gp3", "musicxml/melody.musicxml", "midi/drums.mid", "text/riff.txt"}) {
        INFO(file);
        const auto opened = ghostnote::io::openFile(kCorpus / file);
        REQUIRE(opened.has_value());
        CHECK(opened->song.trackCount() > 0);
        CHECK(opened->song.measureCount() > 0);
    }
}

TEST_CASE("Open: native files, and extensions in any case", "[io]") {
    const auto imported = ghostnote::io::openFile(kCorpus / "gp/band.gp");
    REQUIRE(imported.has_value());
    const auto native = ghostnote::testing::temporaryPath("ghostnote-open-test.GHOST");
    const ghostnote::testing::RemovedAfter removed(native);
    ghostnote::io::saveNative(imported->song, native);
    const auto opened = ghostnote::io::openFile(native);
    REQUIRE(opened.has_value());
    CHECK(opened->song == imported->song);
    CHECK(opened->warnings.empty());
    std::filesystem::remove(native);
}

TEST_CASE("Open: a native file from a newer Ghostnote says what saving here loses", "[io]") {
    const auto imported = ghostnote::io::openFile(kCorpus / "gp/band.gp");
    REQUIRE(imported.has_value());
    const auto newer = ghostnote::testing::temporaryPath("ghostnote-open-test-newer.ghost");
    const ghostnote::testing::RemovedAfter removed(newer);
    saveAsNewer(imported->song, newer);
    const auto opened = ghostnote::io::openFile(newer);
    REQUIRE(opened.has_value());
    CHECK(opened->song == imported->song);
    REQUIRE(opened->warnings.size() == 1);
    CHECK(opened->warnings[0].starts_with("saved by Ghostnote 99.0.0, newer than this one"));
    std::filesystem::remove(newer);
}

TEST_CASE("Open: unsupported and broken files are errors with a reason", "[io]") {
    const auto document = ghostnote::testing::temporaryPath("ghostnote-open-test.doc");
    const ghostnote::testing::RemovedAfter removedDocument(document);
    std::ofstream(document) << "not music";
    const auto unsupported = ghostnote::io::openFile(document);
    REQUIRE_FALSE(unsupported.has_value());
    CHECK(unsupported.error().message.find("unsupported") != std::string::npos);
    std::filesystem::remove(document);

    // Text is read as tablature (ADR-0209): without a staff, it says so.
    const auto text = ghostnote::testing::temporaryPath("ghostnote-open-test.txt");
    const ghostnote::testing::RemovedAfter removedText(text);
    std::ofstream(text) << "not music";
    const auto prose = ghostnote::io::openFile(text);
    REQUIRE_FALSE(prose.has_value());
    CHECK(prose.error().message.starts_with("no tablature found"));
    std::filesystem::remove(text);

    const auto broken = ghostnote::testing::temporaryPath("ghostnote-open-test.gp5");
    const ghostnote::testing::RemovedAfter removedBroken(broken);
    std::ofstream(broken) << "not a guitar pro file";
    CHECK_FALSE(ghostnote::io::openFile(broken).has_value());
    std::filesystem::remove(broken);

    CHECK_FALSE(ghostnote::io::openFile(kCorpus / "gp/missing.gp").has_value());
}

TEST_CASE("Open: the extensions it reads", "[io]") {
    const auto extensions = ghostnote::io::openExtensions();
    for (const std::string_view extension :
         {".ghost", ".gp", ".gpx", ".gp5", ".gp4", ".gp3", ".musicxml", ".xml", ".mxl", ".mid",
          ".midi", ".txt"}) {
        INFO(extension);
        CHECK(std::ranges::find(extensions, extension) != extensions.end());
    }
}

TEST_CASE("Open: no importer gives a beat room", "[io][room]") {
    // Room is the writer's adjustment (ADR-0152): imported music has none.
    const auto extensions = ghostnote::io::openExtensions();
    std::size_t files = 0;
    std::size_t beats = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(kCorpus)) {
        const std::string extension = entry.path().extension().string();
        if (!entry.is_regular_file() ||
            std::ranges::find(extensions, extension) == extensions.end()) {
            continue;
        }
        INFO(entry.path().filename().string());
        const auto opened = ghostnote::io::openFile(entry.path());
        REQUIRE(opened.has_value());
        ++files;
        std::size_t roomy = 0;
        const ghostnote::core::Song& song = opened->song;
        for (std::size_t t = 0; t < song.trackCount(); ++t) {
            for (std::size_t s = 0; s < song.track(t).staffCount(); ++s) {
                for (std::size_t m = 0; m < song.measureCount(); ++m) {
                    for (const ghostnote::core::Voice& voice :
                         song.track(t).staff(s).measure(m).voices) {
                        beats += voice.beats.size();
                        roomy += static_cast<std::size_t>(std::ranges::count_if(
                            voice.beats,
                            [](const ghostnote::core::Beat& beat) { return beat.room != 0; }));
                    }
                }
            }
        }
        CHECK(roomy == 0);
    }
    CHECK(files >= 20); // every format of the corpus
    CHECK(beats > 0);
}
