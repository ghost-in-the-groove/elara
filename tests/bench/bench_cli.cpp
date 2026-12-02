// SPDX-License-Identifier: AGPL-3.0-or-later
// Benchmarks of what the chat's read tool runs on the open song (ADR-0231):
// measures printed in the compact notation and written back by steps. The
// chat's limit is a read under 5 ms on the large song, in a release build.
#include <ghostnote/core/document.hpp>

#include "bench_songs.hpp"
#include "compact_notation.hpp"
#include "edit_steps.hpp"
#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <string>
#include <vector>

using ghostnote::cli::ReadRange;

TEST_CASE("read benchmarks", "[benchmark][cli][read]") {
    const ghostnote::core::Song song = ghostnote::bench::largeSong();
    const ReadRange fourMeasures{.first = 100, .last = 103, .tracks = {}};
    const std::vector<std::string> lines = ghostnote::cli::readLines(song, fourMeasures);

    BENCHMARK("read 4 measures of the large song's 20 tracks") {
        return ghostnote::cli::readLines(song, fourMeasures);
    };
    BENCHMARK("read 4 measures of one track of the large song") {
        return ghostnote::cli::readLines(song, ReadRange{.first = 100, .last = 103, .tracks = {0}});
    };
    BENCHMARK("read the whole large song") {
        return ghostnote::cli::readLines(
            song, ReadRange{.first = 0, .last = song.measureCount() - 1, .tracks = {}});
    };
    BENCHMARK_ADVANCED("write the 4 measures of 20 tracks back, unchanged")
    (Catch::Benchmark::Chronometer meter) {
        ghostnote::core::Document doc(song);
        ghostnote::cli::StepState state;
        meter.measure([&] {
            for (const std::string& line : lines) {
                ghostnote::cli::runStep(doc, line, state);
            }
            return doc.undoCount();
        });
    };
}
