# End-to-end tests of ghostnote-cli. They need no audio hardware.
#
# Most of them are cases written as data in cases/*.toml (ADR-0213): what to
# run, the exit code and the output it must give. cli_cases.py checks them and
# writes one CTest test per case, named cli.<name>; adding or changing a case
# touches no CMake file. Its docstring lists a case's keys.
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
set(GHOSTNOTE_CORPUS "${CMAKE_CURRENT_SOURCE_DIR}/../corpus")

file(GLOB _case_files CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cases/*.toml")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  ${_case_files} "${CMAKE_CURRENT_SOURCE_DIR}/cli_cases.py")
execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli_cases.py" generate
          --cases "${CMAKE_CURRENT_SOURCE_DIR}/cases"
          --cmake "${CMAKE_CURRENT_BINARY_DIR}/cli_cases.cmake"
          --config "${CMAKE_CURRENT_BINARY_DIR}/cli_cases.json"
          --var "corpus=${GHOSTNOTE_CORPUS}"
          --var "out=${CMAKE_CURRENT_BINARY_DIR}"
          --var "src=${CMAKE_CURRENT_SOURCE_DIR}"
          --var "build=${CMAKE_BINARY_DIR}"
          --var "version=${PROJECT_VERSION}"
  RESULT_VARIABLE _cases_result
  ERROR_VARIABLE _cases_error)
if(NOT _cases_result EQUAL 0)
  message(FATAL_ERROR "tests/cli/cases: ${_cases_error}")
endif()
include("${CMAKE_CURRENT_BINARY_DIR}/cli_cases.cmake")

# The runner's own checks: how a case is read, matched and chained.
add_test(NAME cli.cases_runner
  COMMAND "${Python3_EXECUTABLE}" -m unittest --quiet test_cli_cases
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

# Files some cases read, written when CMake configures: a MIDI file that is not
# one, text without tablature, a path in UTF-8 (on Windows through the
# ghostnote-cli manifest), and the notation font's metadata without its OpenType
# font next to it (SVG still works, PDF cannot).
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/damaged.mid" "MThd, but not a MIDI file")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/no-staff.txt" "Only words here.\n---------------\n")
file(COPY_FILE "${GHOSTNOTE_CORPUS}/musicxml/melody.musicxml" "${CMAKE_CURRENT_BINARY_DIR}/canción-曲.musicxml"
  ONLY_IF_DIFFERENT)
file(COPY "${GHOSTNOTE_FONT_DIR}/Bravura.json" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/metadata-only")

# The test instruments, written by programs of their own: a SoundFont of six
# presets that all play one sine wave (ADR-0043), and an SFZ guitar of two
# plucked samples, a map it includes, a release region and an opcode Ghostnote does
# not play (ADR-0066). The cases and the app's tests that play them need these
# fixtures.
add_test(NAME cli.soundfont_write
  COMMAND ghostnote_make_test_soundfont "${CMAKE_CURRENT_BINARY_DIR}/test-soundfont.sf2")
set_tests_properties(cli.soundfont_write PROPERTIES FIXTURES_SETUP cli_soundfont)
add_test(NAME cli.sfz_write COMMAND ghostnote_make_test_sfz "${CMAKE_CURRENT_BINARY_DIR}/test-sfz")
set_tests_properties(cli.sfz_write PROPERTIES FIXTURES_SETUP cli_sfz)

# Snapshot tests: every corpus file imported with --json must give what
# tests/snapshots/import/<folder>/<name>.json holds. To refresh them after an
# intended change: GHOSTNOTE_UPDATE_SNAPSHOTS=1 python scripts/ghostnote.py test -R snapshot
file(GLOB _corpus_files CONFIGURE_DEPENDS
  "${GHOSTNOTE_CORPUS}/musicxml/*.musicxml"
  "${GHOSTNOTE_CORPUS}/musicxml/*.mxl"
  "${GHOSTNOTE_CORPUS}/midi/*.mid"
  "${GHOSTNOTE_CORPUS}/midi/*.kar"
  "${GHOSTNOTE_CORPUS}/gp/*.gp"
  "${GHOSTNOTE_CORPUS}/gp/*.gp[345]"
  "${GHOSTNOTE_CORPUS}/gp/*.gpx"
  "${GHOSTNOTE_CORPUS}/text/*.txt")
foreach(_file IN LISTS _corpus_files)
  file(RELATIVE_PATH _relative "${GHOSTNOTE_CORPUS}" "${_file}")
  string(REGEX REPLACE "\.[^./]+$" "" _name "${_relative}")
  string(REGEX REPLACE "[/.-]" "_" _test "${_name}")
  add_test(NAME cli.snapshot_${_test}
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/check_snapshot.py"
            "$<TARGET_FILE:ghostnote-cli>" "${_file}"
            "${CMAKE_CURRENT_SOURCE_DIR}/../snapshots/import/${_name}.json")
endforeach()

# Render snapshots: every corpus file laid out on A4 pages, all tracks as
# notation and tablature, must write the SVG that
# tests/snapshots/render/<folder>/<name>.svg holds (<name>-1.svg, -2.svg... for
# several pages); the guitar techniques also as notation only and as tablature
# only. Refreshed like the import snapshots.
set(_render_snapshots "${CMAKE_CURRENT_SOURCE_DIR}/../snapshots/render")
foreach(_file IN LISTS _corpus_files)
  file(RELATIVE_PATH _relative "${GHOSTNOTE_CORPUS}" "${_file}")
  string(REGEX REPLACE "\.[^./]+$" "" _name "${_relative}")
  string(REGEX REPLACE "[/.-]" "_" _test "${_name}")
  add_test(NAME cli.render_snapshot_${_test}
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/check_render_snapshot.py"
            "$<TARGET_FILE:ghostnote-cli>" "${_file}" "${_render_snapshots}/${_name}" --view both)
endforeach()
foreach(_view IN ITEMS standard tab)
  add_test(NAME cli.render_snapshot_gp_guitar_techniques_${_view}
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/check_render_snapshot.py"
            "$<TARGET_FILE:ghostnote-cli>" "${GHOSTNOTE_CORPUS}/gp/guitar-techniques.gp"
            "${_render_snapshots}/gp/guitar-techniques-${_view}" --view ${_view})
endforeach()

# The heavy-use measurement (scripts/usage.py) on tiny songs and the CLI only:
# it writes its songs, runs every CLI scenario once through the operating
# system's process counters and prints its table.
add_test(NAME cli.usage_script
  COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/scripts/usage.py"
          --bin "$<TARGET_FILE_DIR:ghostnote-cli>" --no-app --tracks 2 --measures 4
          --huge-measures 8 --runs 1)
set_tests_properties(cli.usage_script PROPERTIES
  PASS_REGULAR_EXPRESSION "[\r\n]\\| cli: export huge as MIDI \\| [0-9.]+ \\|")
