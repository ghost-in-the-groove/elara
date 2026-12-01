# End-to-end tests of elara-cli. They need no audio hardware.

add_test(NAME cli.version COMMAND elara-cli version)
set_tests_properties(cli.version PROPERTIES
  PASS_REGULAR_EXPRESSION "^elara ${PROJECT_VERSION}")

add_test(NAME cli.version_json COMMAND elara-cli --json version)
set_tests_properties(cli.version_json PROPERTIES
  PASS_REGULAR_EXPRESSION "\"version\":\"${PROJECT_VERSION}\",\"commit\":\"([0-9a-f]+)?\",\"commitTime\":[0-9]+}")

# Whether a newer Elara is out, from GitHub's answers saved in files
# (ADR-0192): the highest release newer than the build, nothing when the build
# is as new, and while nothing is released, main's commits since the build.
set(_update "${CMAKE_CURRENT_SOURCE_DIR}/update")
add_test(NAME cli.update_check_release
  COMMAND elara-cli --json update-check --releases "${_update}/releases.json" --build-version 0.2.0)
set_tests_properties(cli.update_check_release PROPERTIES
  PASS_REGULAR_EXPRESSION "\"asked\":\\[\"https://api\\.github\\.com/repos/ghost-in-the-groove/elara/releases\\?per_page=30\"\\],\"status\":\"new-release\",\"version\":\"0\\.3\\.0\",\"head\":\"\",\"changes\":0,\"summary\":\"\",\"date\":\"2026-12-01\",\"page\":\"https://github\\.com/ghost-in-the-groove/elara/releases/tag/v0\\.3\\.0\"")
add_test(NAME cli.update_check_release_text
  COMMAND elara-cli update-check --releases "${_update}/releases.json" --build-version 0.2.0)
set_tests_properties(cli.update_check_release_text PROPERTIES
  PASS_REGULAR_EXPRESSION "^Elara 0\\.3\\.0 is out \\(2026-12-01\\): https://github\\.com/")
add_test(NAME cli.update_check_up_to_date
  COMMAND elara-cli --json update-check --releases "${_update}/releases.json" --build-version 0.3.0)
set_tests_properties(cli.update_check_up_to_date PROPERTIES
  PASS_REGULAR_EXPRESSION "\"status\":\"up-to-date\",\"version\":\"\",")
add_test(NAME cli.update_check_main
  COMMAND elara-cli --json update-check --releases "${_update}/no-releases.json"
    --main "${_update}/main.json"
    --main-link "<https://api.github.com/repositories/1/commits?sha=main&per_page=1&page=12>; rel=\"last\""
    --build-version 0.1.0 --build-commit 1111111111111111111111111111111111111111 --build-time 1795166130)
set_tests_properties(cli.update_check_main PROPERTIES
  PASS_REGULAR_EXPRESSION "/elara/commits\\?sha=main&per_page=1&since=2026-11-20T09:15:31Z\"\\],\"status\":\"new-on-main\",\"version\":\"\",\"head\":\"2+\",\"changes\":12,\"summary\":\"Draw the staves' lines dimmer on the dark page\",\"date\":\"2026-11-28\",\"page\":\"https://github\\.com/ghost-in-the-groove/elara/compare/1+\\.\\.\\.2+\",\"download\":\"https://github\\.com/ghost-in-the-groove/elara/actions/workflows/package\\.yml\\?query=branch%3Amain\"}")
add_test(NAME cli.update_check_needs_main
  COMMAND elara-cli update-check --releases "${_update}/no-releases.json"
    --build-commit 1111111111111111111111111111111111111111 --build-time 1795166130)
set_tests_properties(cli.update_check_needs_main PROPERTIES
  PASS_REGULAR_EXPRESSION "error: the check needs main's commits since this build \\(--main\\)")
add_test(NAME cli.update_check_rate_limited
  COMMAND elara-cli update-check --releases "${_update}/rate-limited.json")
set_tests_properties(cli.update_check_rate_limited PROPERTIES
  PASS_REGULAR_EXPRESSION "error: GitHub answered: API rate limit exceeded")

set(_tone_wav "${CMAKE_CURRENT_BINARY_DIR}/tone.wav")
add_test(NAME cli.render_tone
  COMMAND elara-cli --json render-tone --out "${_tone_wav}" --seconds 0.5 --sample-rate 48000)
set_tests_properties(cli.render_tone PROPERTIES
  PASS_REGULAR_EXPRESSION "\"frames\":24000,\"sampleRate\":48000,\"channels\":1,\"peak\":0\\.2}"
  FIXTURES_SETUP tone_wav)

# 44-byte header + 24000 mono 16-bit frames.
add_test(NAME cli.render_tone_file
  COMMAND "${CMAKE_COMMAND}" -DFILE=${_tone_wav} -DEXPECTED_SIZE=48044
          -P "${CMAKE_CURRENT_SOURCE_DIR}/check_file_size.cmake")
set_tests_properties(cli.render_tone_file PROPERTIES FIXTURES_REQUIRED tone_wav)

# Foot pedals through MIDI (ADR-0199). CI has no MIDI input: the list may be
# empty, and listening to an input that is not there says so. On Linux without
# a sequencer device ALSA writes its own complaint before the list.
add_test(NAME cli.midi_inputs COMMAND elara-cli --json midi-inputs)
set_tests_properties(cli.midi_inputs PROPERTIES
  PASS_REGULAR_EXPRESSION "{\"inputs\":\\[(\\]|{\"name\":)")
add_test(NAME cli.pedal_listen_to_no_input
  COMMAND elara-cli pedal --listen 0.1 --input no-such-input)
set_tests_properties(cli.pedal_listen_to_no_input PROPERTIES
  PASS_REGULAR_EXPRESSION "error: no MIDI input no-such-input")
# A sustain pedal pressed, held, let go and pressed again plays and pauses
# twice; a note starts the next page; a release and an unbound controller ask
# for nothing.
add_test(NAME cli.pedal_messages
  COMMAND elara-cli --json pedal --map "play-pause=cc 64 ch 1" --map "next-page=note 60 ch 1"
          --messages "B0 40 7F" "B0 40 7F" "B0 40 00" "B0 40 7F" "90 3C 40" "B0 01 7F")
set_tests_properties(cli.pedal_messages PROPERTIES
  PASS_REGULAR_EXPRESSION "^{\"messages\":\\[{\"message\":\"B0 40 7F\",\"trigger\":\"cc 64 ch 1\",\"action\":\"play-pause\"},{\"message\":\"B0 40 7F\",\"trigger\":\"cc 64 ch 1\"},{\"message\":\"B0 40 00\"},{\"message\":\"B0 40 7F\",\"trigger\":\"cc 64 ch 1\",\"action\":\"play-pause\"},{\"message\":\"90 3C 40\",\"trigger\":\"note 60 ch 1\",\"action\":\"next-page\"},{\"message\":\"B0 01 7F\",\"trigger\":\"cc 1 ch 1\"}\\]}")
add_test(NAME cli.pedal_messages_text
  COMMAND elara-cli pedal --map "previous-page=program 3 ch 2" --messages "C1 03" "C0 03")
set_tests_properties(cli.pedal_messages_text PROPERTIES
  PASS_REGULAR_EXPRESSION "C1 03: program 3 ch 2, previous-page\r?\nC0 03: program 3 ch 1\r?\n")
add_test(NAME cli.pedal_rejects_map
  COMMAND elara-cli pedal --map "rewind=cc 64 ch 1" --messages "B0 40 7F")
set_tests_properties(cli.pedal_rejects_map PROPERTIES
  PASS_REGULAR_EXPRESSION "--map: \"rewind=cc 64 ch 1\" is not ACTION=TRIGGER")
add_test(NAME cli.pedal_rejects_message
  COMMAND elara-cli pedal --messages "B0 40")
set_tests_properties(cli.pedal_rejects_message PROPERTIES
  PASS_REGULAR_EXPRESSION "--messages: \"B0 40\" is not a MIDI message")

add_test(NAME cli.rejects_bad_arguments
  COMMAND elara-cli render-tone --out "${_tone_wav}" --frequency 5)
set_tests_properties(cli.rejects_bad_arguments PROPERTIES WILL_FAIL TRUE)

# The tuner hears the test tone: 440 Hz is A4, and 31.8 cents sharp of an A4 at 432 Hz.
add_test(NAME cli.tune_tone COMMAND elara-cli --json tune "${_tone_wav}")
set_tests_properties(cli.tune_tone PROPERTIES
  FIXTURES_REQUIRED tone_wav
  PASS_REGULAR_EXPRESSION "\"sampleRate\":48000,\"windows\":13,\"pitched\":13,\"a4\":440,\"frequency\":(439\\.99[0-9]*|440(\\.00[0-9]*)?),\"note\":\"A4\",\"cents\":-?0(\\.0[0-9]*)?,\"clarity\":(0\\.99[0-9]*|1)}")

# A FLAC recording, encoded by libFLAC (audio.flac_against_libflac), tunes the same.
add_test(NAME cli.tune_flac COMMAND elara-cli --json tune "${CMAKE_BINARY_DIR}/tests/flac/a440.flac")
set_tests_properties(cli.tune_flac PROPERTIES
  FIXTURES_REQUIRED flac_files
  PASS_REGULAR_EXPRESSION "\"sampleRate\":44100,.*\"note\":\"A4\",\"cents\":-?0(\\.[0-9]*)?,")

add_test(NAME cli.tune_reference COMMAND elara-cli tune "${_tone_wav}" --a4 432)
set_tests_properties(cli.tune_reference PROPERTIES
  FIXTURES_REQUIRED tone_wav
  PASS_REGULAR_EXPRESSION "^A4 \\+31\\.8 cents \\(440\\.00 Hz, clarity [0-9.]+, 13 of 13 windows\\)")

set(_low_a_wav "${CMAKE_CURRENT_BINARY_DIR}/low_a.wav")
add_test(NAME cli.tune_render_low_a
  COMMAND elara-cli render-tone --out "${_low_a_wav}" --frequency 110 --seconds 0.5)
set_tests_properties(cli.tune_render_low_a PROPERTIES FIXTURES_SETUP low_a_wav)

add_test(NAME cli.tune_string COMMAND elara-cli --json tune "${_low_a_wav}" --tuning guitar)
set_tests_properties(cli.tune_string PROPERTIES
  FIXTURES_REQUIRED low_a_wav
  PASS_REGULAR_EXPRESSION "\"note\":\"A2\",\"cents\":-?0(\\.0[0-9]*)?,\"clarity\":[0-9.]+,\"tuning\":\"[^\"]+\",\"string\":5,\"stringPitch\":\"A2\",\"stringCents\":-?0(\\.0[0-9]*)?}")

add_test(NAME cli.tune_string_text COMMAND elara-cli tune "${_low_a_wav}" --tuning "D2 A2 D3 G3 B3 E4")
set_tests_properties(cli.tune_string_text PROPERTIES
  FIXTURES_REQUIRED low_a_wav
  PASS_REGULAR_EXPRESSION "\nstring 5 \\(A2\\) \\+0\\.0 cents")

add_test(NAME cli.tune_rejects_missing_file
  COMMAND elara-cli tune "${CMAKE_CURRENT_BINARY_DIR}/missing.wav")
set_tests_properties(cli.tune_rejects_missing_file PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.tune_rejects_other_files COMMAND elara-cli tune "${ELARA_CORPUS}/gp/band.gp")
set_tests_properties(cli.tune_rejects_other_files PROPERTIES WILL_FAIL TRUE)

# Listening needs an input device, which CI does not have; bad arguments fail
# before the device is opened.
add_test(NAME cli.listen_rejects_bad_duration COMMAND elara-cli listen --seconds 0)
set_tests_properties(cli.listen_rejects_bad_duration PROPERTIES WILL_FAIL TRUE)
add_test(NAME cli.listen_rejects_unknown_tuning COMMAND elara-cli listen --tuning banjo-9)
set_tests_properties(cli.listen_rejects_unknown_tuning PROPERTIES
  PASS_REGULAR_EXPRESSION "unknown tuning: banjo-9")

add_test(NAME cli.tune_rejects_unknown_tuning
  COMMAND elara-cli tune "${_tone_wav}" --tuning banjo-9)
set_tests_properties(cli.tune_rejects_unknown_tuning PROPERTIES
  FIXTURES_REQUIRED tone_wav
  WILL_FAIL TRUE)

add_test(NAME cli.pitch_from_text COMMAND elara-cli --json pitch "F#3")
set_tests_properties(cli.pitch_from_text PROPERTIES
  PASS_REGULAR_EXPRESSION "\"pitch\":\"F#3\",\"step\":\"F\",\"alter\":1,\"octave\":3,\"midi\":54,")

add_test(NAME cli.pitch_from_midi_with_flats COMMAND elara-cli --json pitch 61 --flats)
set_tests_properties(cli.pitch_from_midi_with_flats PROPERTIES
  PASS_REGULAR_EXPRESSION "\"pitch\":\"Db4\",\"step\":\"D\",\"alter\":-1,\"octave\":4,\"midi\":61,")

add_test(NAME cli.pitch_frequency COMMAND elara-cli --json pitch A4 --a4 432)
set_tests_properties(cli.pitch_frequency PROPERTIES
  PASS_REGULAR_EXPRESSION "\"midi\":69,\"frequency\":432}")

add_test(NAME cli.pitch_rejects_bad_text COMMAND elara-cli pitch H4)
set_tests_properties(cli.pitch_rejects_bad_text PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.pitch_rejects_midi_out_of_range COMMAND elara-cli pitch 128)
set_tests_properties(cli.pitch_rejects_midi_out_of_range PROPERTIES WILL_FAIL TRUE)

# Tuning and fretboard mapping.
add_test(NAME cli.fret_standard_guitar
  COMMAND elara-cli --json fret --tuning guitar --string 6 --fret 3)
set_tests_properties(cli.fret_standard_guitar PROPERTIES
  PASS_REGULAR_EXPRESSION "\"string\":6,\"fret\":3,\"capo\":0,\"midi\":43,\"pitch\":\"G2\"")

add_test(NAME cli.fret_with_capo_and_custom_tuning
  COMMAND elara-cli --json fret --tuning "D2 A2 D3 G3 B3 E4" --capo 2 --string 6 --fret 0)
set_tests_properties(cli.fret_with_capo_and_custom_tuning PROPERTIES
  PASS_REGULAR_EXPRESSION "\"capo\":2,\"midi\":40,\"pitch\":\"E2\"")

add_test(NAME cli.positions_for_pitch
  COMMAND elara-cli --json positions C4 --tuning guitar --max-fret 12)
set_tests_properties(cli.positions_for_pitch PROPERTIES
  PASS_REGULAR_EXPRESSION "\"positions\":\\[{\"string\":2,\"fret\":1},{\"string\":3,\"fret\":5},{\"string\":4,\"fret\":10}\\]")

add_test(NAME cli.tunings_lists_presets COMMAND elara-cli --json tunings)
set_tests_properties(cli.tunings_lists_presets PROPERTIES
  PASS_REGULAR_EXPRESSION "{\"name\":\"bass-5\",\"strings\":\"B0 E1 A1 D2 G2\"}")

add_test(NAME cli.fret_rejects_unknown_tuning
  COMMAND elara-cli fret --tuning theremin --string 1 --fret 0)
set_tests_properties(cli.fret_rejects_unknown_tuning PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.fret_rejects_missing_string
  COMMAND elara-cli fret --tuning bass --string 5 --fret 0)
set_tests_properties(cli.fret_rejects_missing_string PROPERTIES WILL_FAIL TRUE)

# Key signatures, spelling in context and meters.
add_test(NAME cli.key_with_sharps COMMAND elara-cli --json key "D major")
set_tests_properties(cli.key_with_sharps PROPERTIES
  PASS_REGULAR_EXPRESSION "\"key\":\"D major\",\"fifths\":2,\"mode\":\"major\",\"tonic\":\"D\",\"accidentals\":\\[\"F#\",\"C#\"\\]")

add_test(NAME cli.key_with_flats COMMAND elara-cli --json key "bb minor")
set_tests_properties(cli.key_with_flats PROPERTIES
  PASS_REGULAR_EXPRESSION "\"key\":\"Bb minor\",\"fifths\":-5,\"mode\":\"minor\",\"tonic\":\"Bb\",\"accidentals\":\\[\"Bb\",\"Eb\",\"Ab\",\"Db\",\"Gb\"\\]")

add_test(NAME cli.key_rejects_eight_sharps COMMAND elara-cli key "G# major")
set_tests_properties(cli.key_rejects_eight_sharps PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.spell_leading_tone_in_minor COMMAND elara-cli --json spell 61 --key "D minor")
set_tests_properties(cli.spell_leading_tone_in_minor PROPERTIES
  PASS_REGULAR_EXPRESSION "\"midi\":61,\"key\":\"D minor\",\"pitch\":\"C#4\"")

add_test(NAME cli.spell_in_flat_key COMMAND elara-cli --json spell 61 --key "F major")
set_tests_properties(cli.spell_in_flat_key PROPERTIES
  PASS_REGULAR_EXPRESSION "\"pitch\":\"Db4\"")

add_test(NAME cli.meter_compound_time
  COMMAND elara-cli --json meter 6/8 --bpm 60 --beat-unit dotted-quarter)
set_tests_properties(cli.meter_compound_time PROPERTIES
  PASS_REGULAR_EXPRESSION "\"time\":\"6/8\",\"measureLength\":\"3/4\",\"beatLength\":\"1/8\",\"tempo\":{\"bpm\":60,\"beatUnit\":\"dotted-quarter\"},\"secondsPerMeasure\":2}")

add_test(NAME cli.meter_rejects_bad_meter COMMAND elara-cli meter 5/3)
set_tests_properties(cli.meter_rejects_bad_meter PROPERTIES WILL_FAIL TRUE)

# Rests that complete a measure.
add_test(NAME cli.rests_compound_meter COMMAND elara-cli --json rests 6/8 8)
set_tests_properties(cli.rests_compound_meter PROPERTIES
  PASS_REGULAR_EXPRESSION "\"time\":\"6/8\",\"written\":\\[\"8\"\\],\"fill\":\"incomplete\",\"rests\":\\[\"8\",\"8\",\"4\\.\"\\]")

add_test(NAME cli.rests_after_triplet COMMAND elara-cli --json rests 4/4 "8*3:2")
set_tests_properties(cli.rests_after_triplet PROPERTIES
  PASS_REGULAR_EXPRESSION "\"rests\":\\[\"8\\*3:2\",\"8\\*3:2\",\"4\",\"2\"\\]")

add_test(NAME cli.rests_complete_measure COMMAND elara-cli --json rests 3/4 2.)
set_tests_properties(cli.rests_complete_measure PROPERTIES
  PASS_REGULAR_EXPRESSION "\"fill\":\"complete\",\"rests\":\\[\\]")

add_test(NAME cli.rests_rejects_overfull COMMAND elara-cli rests 4/4 1 4)
set_tests_properties(cli.rests_rejects_overfull PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.rests_rejects_bad_duration COMMAND elara-cli rests 4/4 3)
set_tests_properties(cli.rests_rejects_bad_duration PROPERTIES WILL_FAIL TRUE)

# Undoable edits on a new song (ADR-0005).
add_test(NAME cli.edit_undo_and_redo_history
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 4" "time 2 6/8" undo)
set_tests_properties(cli.edit_undo_and_redo_history PROPERTIES
  PASS_REGULAR_EXPRESSION "\"measureCount\":4,.*\"undo\":{\"count\":2,\"next\":\"Insert measures\"},\"redo\":{\"count\":1,\"next\":\"Change time signature\"},\"historyBytes\":[0-9]+,\"modified\":true")

# The history says how much it holds: a removed track is kept to undo (ADR-0121).
add_test(NAME cli.edit_history_bytes
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 4" "remove-track 0")
set_tests_properties(cli.edit_history_bytes PROPERTIES
  PASS_REGULAR_EXPRESSION "\"historyBytes\":[1-9][0-9]+,")
add_test(NAME cli.edit_history_bytes_none
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 4")
set_tests_properties(cli.edit_history_bytes_none PROPERTIES
  PASS_REGULAR_EXPRESSION "\"historyBytes\":0,")

# A signature change runs until the next change, as in the app.
add_test(NAME cli.edit_signature_runs_to_next_change
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 4" "time 2 6/8"
    "time 1 3/4" "key 0 D major")
set_tests_properties(cli.edit_signature_runs_to_next_change PROPERTIES
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{\"time\":\"4/4\",\"key\":\"D major\"},{\"time\":\"3/4\",\"key\":\"D major\"},{\"time\":\"6/8\",\"key\":\"D major\"},{\"time\":\"6/8\",\"key\":\"D major\"}\\].*\"undo\":{\"count\":5,")

add_test(NAME cli.edit_reports_incomplete_measure
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 1" "note 0 0 6 3 4")
set_tests_properties(cli.edit_reports_incomplete_measure PROPERTIES
  PASS_REGULAR_EXPRESSION "\"notes\":1}.*\"issues\":\\[{\"kind\":\"voice-incomplete\",\"track\":0,\"staff\":0,\"measure\":0,\"voice\":0,\"beat\":null,\"note\":null,\"gap\":\"3/4\",\"rests\":\\[\"4\",\"2\"\\]}\\]")

# How much a voice is short or long, and the rests that fill a short one; a
# long voice has none, nor has a gap after an unfinished 5:3 tuplet.
add_test(NAME cli.edit_reports_overfull_measure
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 1" "note 0 0 6 3 1"
    "note 0 0 6 5 4")
set_tests_properties(cli.edit_reports_overfull_measure PROPERTIES
  PASS_REGULAR_EXPRESSION "\"issues\":\\[{\"kind\":\"voice-overfull\",[^}]*\"gap\":\"-1/4\",\"rests\":null}\\]")
add_test(NAME cli.edit_reports_unfillable_gap
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 1" "note 0 0 6 3 8*5:3")
set_tests_properties(cli.edit_reports_unfillable_gap PROPERTIES
  PASS_REGULAR_EXPRESSION "\"kind\":\"voice-incomplete\",[^}]*\"gap\":\"37/40\",\"rests\":null}")
add_test(NAME cli.edit_reports_gap_text
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "note 0 0 6 3 4"
    "note 0 0 6 5 8" "note 0 1 6 3 1" "note 0 1 6 5 8")
set_tests_properties(cli.edit_reports_gap_text PROPERTIES
  PASS_REGULAR_EXPRESSION "issue: voice-incomplete \\(track 0, staff 0, measure 0, voice 0\\): 5/8 short, rests 8 2[\r\n]+  issue: voice-overfull \\(track 0, staff 0, measure 1, voice 0\\): 1/8 long")

add_test(NAME cli.edit_fill_completes_measure
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 1" "note 0 0 6 3 4" "fill 0 0")
set_tests_properties(cli.edit_fill_completes_measure PROPERTIES
  PASS_REGULAR_EXPRESSION "\"beats\":3,\"notes\":1}.*\"issues\":\\[\\]")

# Filling the short voices of a range with rests, one undo step; a voice
# whose gap no rests write is left and counted (ADR-0021).
add_test(NAME cli.edit_fill_rests
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 3" "note 0 0 6 3 4"
    "note 0 1 6 3 8*5:3" "note 0 2 6 3 2" "fill-rests 0 0 2")
set_tests_properties(cli.edit_fill_rests PROPERTIES
  PASS_REGULAR_EXPRESSION "\"issues\":\\[{\"kind\":\"voice-incomplete\",\"track\":0,\"staff\":0,\"measure\":1,[^]]*\\].*\"undo\":{\"count\":6,\"next\":\"Fill with rests\"}.*\"restsFilled\":{\"filled\":2,\"left\":1}")
add_test(NAME cli.edit_fill_rests_text
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "note 0 1 6 3 4"
    "fill-rests 0 1")
set_tests_properties(cli.edit_fill_rests_text PROPERTIES
  PASS_REGULAR_EXPRESSION "no issues.*undo: Fill with rests.*rests: 1 voice\\(s\\) filled, 0 left short")
add_test(NAME cli.edit_fill_rests_outside
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "fill-rests 0 1 2")
set_tests_properties(cli.edit_fill_rests_outside PROPERTIES WILL_FAIL TRUE)
# Fretting (ADR-0196): G3 written at the 15th fret before A3, B3 and C4 in
# the open position goes to the open G string; the report changes nothing.
set(ELARA_CLI_FRETTING "${CMAKE_CURRENT_BINARY_DIR}/cli-fretting.elara")
add_test(NAME cli.edit_writes_a_jump
  COMMAND elara-cli --json edit --out "${ELARA_CLI_FRETTING}" "add-track electric-guitar"
    "append-measures 1" "note 0 0 6 15 4" "note 0 0 3 2 4" "note 0 0 2 0 4" "note 0 0 2 1 4")
set_tests_properties(cli.edit_writes_a_jump PROPERTIES
  FIXTURES_SETUP cli_fretting
  PASS_REGULAR_EXPRESSION "\"notes\":4")
add_test(NAME cli.fretting COMMAND elara-cli --json fretting "${ELARA_CLI_FRETTING}")
set_tests_properties(cli.fretting PROPERTIES
  FIXTURES_REQUIRED cli_fretting
  PASS_REGULAR_EXPRESSION "\"before\":{\"shifts\":1,\"frets\":10,\"stretches\":0},\"after\":{\"shifts\":0,\"frets\":0,\"stretches\":0},\"moves\":\\[{\"track\":0,\"staff\":0,\"measure\":0,\"voice\":0,\"beat\":0,\"note\":0,\"from\":{\"string\":6,\"fret\":15},\"to\":{\"string\":3,\"fret\":0}}\\]}")
add_test(NAME cli.fretting_text COMMAND elara-cli fretting "${ELARA_CLI_FRETTING}")
set_tests_properties(cli.fretting_text PROPERTIES
  FIXTURES_REQUIRED cli_fretting
  PASS_REGULAR_EXPRESSION "hand before: 1 shift over 10 frets, 0 stretches.hand after: 0 shifts over 0 frets, 0 stretches.*1 note\\(s\\) moved.*track 1 measure 1 voice 1 beat 1: string 6 fret 15 -> string 3 fret 0")
add_test(NAME cli.fretting_measures
  COMMAND elara-cli --json fretting "${ELARA_CLI_FRETTING}" --measures 0 1 --track 0)
set_tests_properties(cli.fretting_measures PROPERTIES
  FIXTURES_REQUIRED cli_fretting
  PASS_REGULAR_EXPRESSION "\"to\":{\"string\":3,\"fret\":0}")
add_test(NAME cli.fretting_rejects_missing_track
  COMMAND elara-cli fretting "${ELARA_CLI_FRETTING}" --track 3)
set_tests_properties(cli.fretting_rejects_missing_track PROPERTIES
  FIXTURES_REQUIRED cli_fretting
  PASS_REGULAR_EXPRESSION "no such track")
add_test(NAME cli.edit_fretting
  COMMAND elara-cli --json edit --in "${ELARA_CLI_FRETTING}" "fretting measures 0 1 tracks 0")
set_tests_properties(cli.edit_fretting PROPERTIES
  FIXTURES_REQUIRED cli_fretting
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":1,\"next\":\"Choose strings and frets\"}.*\"fretting\":{\"moved\":1,\"before\":{\"shifts\":1,\"frets\":10,\"stretches\":0},\"after\":{\"shifts\":0,\"frets\":0,\"stretches\":0}}")
add_test(NAME cli.edit_fretting_text
  COMMAND elara-cli edit --in "${ELARA_CLI_FRETTING}" "fretting")
set_tests_properties(cli.edit_fretting_text PROPERTIES
  FIXTURES_REQUIRED cli_fretting
  PASS_REGULAR_EXPRESSION "undo: Choose strings and frets.*fretting: 1 note\\(s\\) moved; hand before: 1 shift over 10 frets, 0 stretches; after: 0 shifts over 0 frets, 0 stretches")
add_test(NAME cli.edit_fretting_rejects_word
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "fretting bars 0")
set_tests_properties(cli.edit_fretting_rejects_word PROPERTIES
  PASS_REGULAR_EXPRESSION "fretting: expected measures or tracks: bars")
# Insert mode: a fret typed on the second of two quarters goes on a new beat
# before it, which the measure's third beat now is.
add_test(NAME cli.edit_insert_mode
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 1" "note 0 0 6 3 4"
    "note 0 0 5 2 4" "caret 0 0 1" "typing insert" "fret 5")
set_tests_properties(cli.edit_insert_mode PROPERTIES
  PASS_REGULAR_EXPRESSION "\"beats\":3,\"notes\":3}.*\"caret\":{\"track\":0,\"staff\":0,\"measure\":0,\"voice\":0,\"beat\":1,.*\"undo\":{\"count\":[0-9]+,\"next\":\"Insert note\"}.*\"typing\":\"insert\",\"historyBytes\"")
add_test(NAME cli.edit_insert_mode_text
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "note 0 0 6 3 4"
    "caret 0 0 0" "typing insert" "fret 5" "typing overwrite" "fret 7")
set_tests_properties(cli.edit_insert_mode_text PROPERTIES
  PASS_REGULAR_EXPRESSION "undo: Enter note \\([0-9]+ step\\(s\\)\\)")
set_tests_properties(cli.edit_insert_mode_text PROPERTIES
  FAIL_REGULAR_EXPRESSION "typing: insert")
add_test(NAME cli.edit_typing_unknown
  COMMAND elara-cli edit "add-track electric-guitar" "typing sideways")
set_tests_properties(cli.edit_typing_unknown PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.edit_save_point_survives_undo_redo
  COMMAND elara-cli --json edit "title Etude" "append-measures 2" save undo redo)
set_tests_properties(cli.edit_save_point_survives_undo_redo PROPERTIES
  PASS_REGULAR_EXPRESSION "\"title\":\"Etude\".*\"modified\":false}")

# Song credits (ADR-0059): each line on its own, as one undo step; a credit
# with no text clears the line, and one that reads the text already is no edit.
set(ELARA_CLI_CREDITS "${CMAKE_CURRENT_BINARY_DIR}/cli-credits.elara")
add_test(NAME cli.edit_sets_credits
  COMMAND elara-cli --json edit --out "${ELARA_CLI_CREDITS}" "title Etude"
    "credit subtitle for two guitars" "credit album Studies" "credit words A. Poet"
    "credit copyright CC0" "credit transcriber Someone" "credit artist The Band"
    "credit artist" "credit album Studies")
set_tests_properties(cli.edit_sets_credits PROPERTIES
  FIXTURES_SETUP cli_credits
  PASS_REGULAR_EXPRESSION "\"title\":\"Etude\".*\"undo\":{\"count\":8,\"next\":\"Edit song info\"}")
add_test(NAME cli.dump_credits COMMAND elara-cli --json dump "${ELARA_CLI_CREDITS}")
set_tests_properties(cli.dump_credits PROPERTIES
  FIXTURES_REQUIRED cli_credits
  PASS_REGULAR_EXPRESSION "\"info\":{\"title\":\"Etude\",\"subtitle\":\"for two guitars\",\"album\":\"Studies\",\"words\":\"A. Poet\",\"copyright\":\"CC0\",\"transcriber\":\"Someone\"}")
add_test(NAME cli.edit_rejects_unknown_credit COMMAND elara-cli edit "credit composer Someone")
set_tests_properties(cli.edit_rejects_unknown_credit PROPERTIES
  PASS_REGULAR_EXPRESSION "credit: title, subtitle, artist, album, words, music, copyright, transcriber or notes, not composer")

# Sections (ADR-0062): named where they start; no name takes one off.
set(ELARA_CLI_SECTIONS "${CMAKE_CURRENT_BINARY_DIR}/cli-sections.elara")
add_test(NAME cli.edit_names_sections
  COMMAND elara-cli --json edit --out "${ELARA_CLI_SECTIONS}" "add-track electric-guitar"
    "append-measures 4" "section 0 Intro" "section 2 First chorus" "section 3 Bridge"
    "section 3")
set_tests_properties(cli.edit_names_sections PROPERTIES
  FIXTURES_SETUP cli_sections
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":6,\"next\":\"Change section\"}")
add_test(NAME cli.dump_sections COMMAND elara-cli --json dump "${ELARA_CLI_SECTIONS}")
set_tests_properties(cli.dump_sections PROPERTIES
  FIXTURES_REQUIRED cli_sections
  PASS_REGULAR_EXPRESSION "\"section\":\"Intro\"},{[^}]*},{[^}]*\"section\":\"First chorus\"},{[^}]*}\\]")
add_test(NAME cli.edit_rejects_section_past_the_end
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "section 5 Outro")
set_tests_properties(cli.edit_rejects_section_past_the_end PROPERTIES
  PASS_REGULAR_EXPRESSION "section: no measure 5")

# A track's name, to the end of the step; undoable as "Rename track".
add_test(NAME cli.edit_renames_track
  COMMAND elara-cli --json edit "add-track electric-bass" "rename-track 0 Bass, fingers")
set_tests_properties(cli.edit_renames_track PROPERTIES
  PASS_REGULAR_EXPRESSION "\"name\":\"Bass, fingers\".*\"next\":\"Rename track\"")

add_test(NAME cli.edit_rejects_rename_of_a_missing_track
  COMMAND elara-cli edit "add-track electric-bass" "rename-track 3 Nobody")
set_tests_properties(cli.edit_rejects_rename_of_a_missing_track PROPERTIES
  PASS_REGULAR_EXPRESSION "step 2 \\(rename-track 3 Nobody\\)")

# A track's General MIDI program, the sound it plays with (ADR-0206);
# undoable as "Change sound". A drum track plays the kit whatever it says.
add_test(NAME cli.edit_sets_track_program
  COMMAND elara-cli --json edit "add-track electric-guitar" "add-track drum-kit" "program 0 29")
set_tests_properties(cli.edit_sets_track_program PROPERTIES
  PASS_REGULAR_EXPRESSION "\"name\":\"Electric Guitar\",\"kind\":\"fretted\",\"program\":29,\"sound\":\"Overdriven Guitar\",\"mix\".*\"name\":\"Drums\",\"kind\":\"percussion\",\"program\":null,\"sound\":null,.*\"next\":\"Change sound\"")

add_test(NAME cli.edit_rejects_program_on_drums
  COMMAND elara-cli edit "add-track drum-kit" "program 0 5")
set_tests_properties(cli.edit_rejects_program_on_drums PROPERTIES
  PASS_REGULAR_EXPRESSION "step 2 \\(program 0 5\\).*plays the kit")

add_test(NAME cli.edit_rejects_program_out_of_range
  COMMAND elara-cli edit "add-track electric-guitar" "program 0 128")
set_tests_properties(cli.edit_rejects_program_out_of_range PROPERTIES
  PASS_REGULAR_EXPRESSION "step 2 \\(program 0 128\\).*from 0 to 127")

add_test(NAME cli.edit_sets_track_mix
  COMMAND elara-cli --json edit "add-track electric-bass" "mix 0 0.5 -0.25 solo")
set_tests_properties(cli.edit_sets_track_mix PROPERTIES
  PASS_REGULAR_EXPRESSION "\"mix\":{\"volume\":0.5,\"pan\":-0.25,\"mute\":false,\"solo\":true}.*\"next\":\"Change mix\"")

add_test(NAME cli.edit_rejects_mix_out_of_range
  COMMAND elara-cli edit "add-track electric-bass" "mix 0 1.5 0")
set_tests_properties(cli.edit_rejects_mix_out_of_range PROPERTIES
  PASS_REGULAR_EXPRESSION "Track: volume must be from 0 to 1")

# Volume and pan changing during the song (ADR-0191).
add_test(NAME cli.edit_sets_mix_changes
  COMMAND elara-cli --json edit "add-track electric-bass" "append-measures 4"
    "mix-change 0 2 volume 0.25 at 1/2 gradual" "mix-change 0 3 pan -1")
set_tests_properties(cli.edit_sets_mix_changes PROPERTIES
  PASS_REGULAR_EXPRESSION "\"mixChanges\":2,.*\"undo\":{\"count\":4,\"next\":\"Change mix changes\"}")

add_test(NAME cli.edit_removes_a_mix_change
  COMMAND elara-cli --json edit "add-track electric-bass" "append-measures 4"
    "mix-change 0 2 volume 0.25" "mix-change 0 2 pan 0.5" "mix-change 0 2 volume none")
set_tests_properties(cli.edit_removes_a_mix_change PROPERTIES
  PASS_REGULAR_EXPRESSION "\"mixChanges\":1,.*\"undo\":{\"count\":5,")

add_test(NAME cli.edit_rejects_a_mix_change_outside_the_song
  COMMAND elara-cli edit "add-track electric-bass" "append-measures 2" "mix-change 0 5 volume 0.5")
set_tests_properties(cli.edit_rejects_a_mix_change_outside_the_song PROPERTIES
  PASS_REGULAR_EXPRESSION "no measure 6 for a mix change")

add_test(NAME cli.edit_rejects_a_mix_change_of_another_kind
  COMMAND elara-cli edit "add-track electric-bass" "append-measures 2" "mix-change 0 1 reverb 0.5")
set_tests_properties(cli.edit_rejects_a_mix_change_of_another_kind PROPERTIES
  PASS_REGULAR_EXPRESSION "not volume, pan or program: reverb")

# A track's sound changing during the song (ADR-0208): a program change is a
# mix change, played as a point of its own.
set(ELARA_CLI_PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/cli-program-changes.elara")
add_test(NAME cli.edit_sets_a_program_change
  COMMAND elara-cli --json edit --out "${ELARA_CLI_PROGRAMS}" "add-track electric-guitar"
    "append-measures 2" "note 0 0 1 0 4" "note 0 1 1 0 4" "mix-change 0 1 program 29")
set_tests_properties(cli.edit_sets_a_program_change PROPERTIES
  FIXTURES_SETUP cli_program_changes
  PASS_REGULAR_EXPRESSION "\"mixChanges\":1,.*\"undo\":{\"count\":5,\"next\":\"Change mix changes\"}")
add_test(NAME cli.sequence_lists_program_points
  COMMAND elara-cli --json sequence "${ELARA_CLI_PROGRAMS}")
set_tests_properties(cli.sequence_lists_program_points PROPERTIES
  FIXTURES_REQUIRED cli_program_changes
  PASS_REGULAR_EXPRESSION "\"mixPoints\":\\[{\"track\":0,\"parameter\":\"program\",\"time\":2,\"value\":29}\\]")
add_test(NAME cli.render_draws_a_sound_change
  COMMAND elara-cli --json render "${ELARA_CLI_PROGRAMS}")
set_tests_properties(cli.render_draws_a_sound_change PROPERTIES
  FIXTURES_REQUIRED cli_program_changes
  PASS_REGULAR_EXPRESSION "\"sound\":1[,}]")
add_test(NAME cli.edit_rejects_a_gradual_program_change
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2"
    "mix-change 0 1 program 29 gradual")
set_tests_properties(cli.edit_rejects_a_gradual_program_change PROPERTIES
  PASS_REGULAR_EXPRESSION "a program change is a General MIDI program from 0 to 127, at once")
add_test(NAME cli.edit_rejects_a_program_change_on_drums
  COMMAND elara-cli edit "add-track drum-kit" "append-measures 2" "mix-change 0 1 program 29")
set_tests_properties(cli.edit_rejects_a_program_change_on_drums PROPERTIES
  PASS_REGULAR_EXPRESSION "a drum track plays the kit, not a program")


# Keyboard entry at a caret (ADR-0021).
add_test(NAME cli.edit_types_frets_at_the_caret
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 2" "caret 0 0 0 6"
    "duration 8" "fret 3" right up "fret 2" right "duration 4" "fret 0")
set_tests_properties(cli.edit_types_frets_at_the_caret PROPERTIES
  PASS_REGULAR_EXPRESSION "\"beats\":3,\"notes\":3}.*\"caret\":{\"track\":0,\"staff\":0,\"measure\":0,\"voice\":0,\"beat\":2,\"string\":5,\"freeSlot\":false},\"input\":\"4\",\"undo\":{\"count\":5,\"next\":\"Enter note\"}")

add_test(NAME cli.edit_deletes_at_the_caret
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 1" "caret 0 0 0 1"
    "fret 0" "duration 2" delete delete)
set_tests_properties(cli.edit_deletes_at_the_caret PROPERTIES
  PASS_REGULAR_EXPRESSION "\"beats\":0,\"notes\":0}.*\"caret\":{\"track\":0,\"staff\":0,\"measure\":0,\"voice\":0,\"beat\":0,\"string\":1,\"freeSlot\":true},\"input\":\"2\",\"undo\":{\"count\":6,\"next\":\"Delete\"}")

# Note names (ADR-0034): each in the octave nearest the previous note, a chord
# note above the highest, then a semitone down; on tablature the caret moves to
# the string that reaches the note.
set(ELARA_CLI_NAMES "${CMAKE_CURRENT_BINARY_DIR}/cli-note-names.elara")
add_test(NAME cli.edit_types_note_names
  COMMAND elara-cli --json edit --out "${ELARA_CLI_NAMES}" "add-track flute" "append-measures 1"
    "caret 0 0 0" "pitch C" right "pitch E" "pitch G add" right "pitch A" "shift -1")
set_tests_properties(cli.edit_types_note_names PROPERTIES
  FIXTURES_SETUP cli_note_names
  PASS_REGULAR_EXPRESSION "\"caret\":{\"track\":0,\"staff\":0,\"measure\":0,\"voice\":0,\"beat\":2,\"string\":1,\"freeSlot\":false},\"input\":\"4\",\"undo\":{\"count\":7,\"next\":\"Change pitch\"}")
add_test(NAME cli.dump_note_names COMMAND elara-cli --json dump "${ELARA_CLI_NAMES}")
set_tests_properties(cli.dump_note_names PROPERTIES
  FIXTURES_REQUIRED cli_note_names
  PASS_REGULAR_EXPRESSION "\"measures\":\\[\\[\\[{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"C5\"}\\]},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"G5\"},{\"pitch\":\"E5\"}\\]},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"G#5\"}\\]}\\]\\]\\]")
# Notes put where they are written, as a click puts them (ADR-0200): a note
# name with an octave keeps it, and one added to a chord takes its place among
# the notes. A click's note on the staff, and none away from the music.
set(ELARA_CLI_WRITTEN "${CMAKE_CURRENT_BINARY_DIR}/cli-written-notes.elara")
add_test(NAME cli.edit_puts_written_notes
  COMMAND elara-cli --json edit --out "${ELARA_CLI_WRITTEN}" "add-track flute" "append-measures 1"
    "caret 0 0 0" "pitch E6" right "pitch F4" "pitch A4 add")
set_tests_properties(cli.edit_puts_written_notes PROPERTIES
  FIXTURES_SETUP cli_written_notes
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":5,\"next\":\"Enter note\"}")
add_test(NAME cli.dump_written_notes COMMAND elara-cli --json dump "${ELARA_CLI_WRITTEN}")
set_tests_properties(cli.dump_written_notes PROPERTIES
  FIXTURES_REQUIRED cli_written_notes
  PASS_REGULAR_EXPRESSION "\"measures\":\\[\\[\\[{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"E6\"}\\]},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"A4\"},{\"pitch\":\"F4\"}\\]}\\]\\]\\]")
add_test(NAME cli.render_note_at
  COMMAND elara-cli --json render "${ELARA_CLI_WRITTEN}" --note-at 0 12 -1)
set_tests_properties(cli.render_note_at PROPERTIES
  FIXTURES_REQUIRED cli_written_notes
  PASS_REGULAR_EXPRESSION "\"noteAt\":{\"page\":0,\"x\":12,\"y\":-1,\"written\":\"A5\",\"track\":0,\"staff\":0,\"measure\":0,\"beat\":1,\"head\":\\[")
add_test(NAME cli.render_note_at_text
  COMMAND elara-cli render "${ELARA_CLI_WRITTEN}" --note-at 0 12 2)
set_tests_properties(cli.render_note_at_text PROPERTIES
  FIXTURES_REQUIRED cli_written_notes
  PASS_REGULAR_EXPRESSION "note at page 1, x 12, y 2: B4 on measure 1, beat 2, track 1, staff 1")
add_test(NAME cli.render_note_at_nothing
  COMMAND elara-cli --json render "${ELARA_CLI_WRITTEN}" --note-at 0 7.664 40)
set_tests_properties(cli.render_note_at_nothing PROPERTIES
  FIXTURES_REQUIRED cli_written_notes
  PASS_REGULAR_EXPRESSION "\"noteAt\":{\"page\":0,\"x\":7.664,\"y\":40,\"written\":null}")
# Voices: the caret's voice picks where typing goes, the first voice keeps its
# notes; voices are 1 to 4.
set(ELARA_CLI_VOICES "${CMAKE_CURRENT_BINARY_DIR}/cli-voices.elara")
add_test(NAME cli.edit_types_in_voice_two
  COMMAND elara-cli --json edit --out "${ELARA_CLI_VOICES}" "add-track flute" "append-measures 1"
    "caret 0 0 0" "pitch C" "voice 2" "pitch E")
set_tests_properties(cli.edit_types_in_voice_two PROPERTIES
  FIXTURES_SETUP cli_voices
  PASS_REGULAR_EXPRESSION "\"caret\":{\"track\":0,\"staff\":0,\"measure\":0,\"voice\":1,\"beat\":0,\"string\":1,\"freeSlot\":false}")
add_test(NAME cli.dump_voice_two COMMAND elara-cli --json dump "${ELARA_CLI_VOICES}")
set_tests_properties(cli.dump_voice_two PROPERTIES
  FIXTURES_REQUIRED cli_voices
  PASS_REGULAR_EXPRESSION "\"measures\":\\[\\[\\[{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"C5\"}\\]}\\],\\[{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"E5\"}\\]}\\]\\]\\]")
# The input duration follows the beat the caret moves to, as the app's keys
# have it (ADR-0127): back on the eighth, typing uses eighths again.
add_test(NAME cli.edit_input_follows_the_caret
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "duration 8" "fret 3"
    right "duration 2" "fret 5" left)
set_tests_properties(cli.edit_input_follows_the_caret PROPERTIES
  PASS_REGULAR_EXPRESSION "beat 0, string 1; input 8")
add_test(NAME cli.edit_rejects_voice_five
  COMMAND elara-cli edit "add-track flute" "append-measures 1" "voice 5")
set_tests_properties(cli.edit_rejects_voice_five PROPERTIES
  PASS_REGULAR_EXPRESSION "voice: 1 to 4, not 5")
add_test(NAME cli.edit_note_name_on_tablature
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 1" "caret 0 0 0 1"
    "pitch A")
set_tests_properties(cli.edit_note_name_on_tablature PROPERTIES
  PASS_REGULAR_EXPRESSION "\"caret\":{\"track\":0,\"staff\":0,\"measure\":0,\"voice\":0,\"beat\":0,\"string\":3,\"freeSlot\":false}")
add_test(NAME cli.edit_rejects_note_name_on_drums
  COMMAND elara-cli edit "add-track drum-kit" "append-measures 1" "pitch C")
add_test(NAME cli.edit_rejects_unknown_note_name
  COMMAND elara-cli edit "add-track flute" "append-measures 1" "pitch H")
set_tests_properties(cli.edit_rejects_note_name_on_drums PROPERTIES
  PASS_REGULAR_EXPRESSION "refused: no-note-names")
set_tests_properties(cli.edit_rejects_unknown_note_name PROPERTIES
  PASS_REGULAR_EXPRESSION "pitch: not a note name \\(C to B\\): H")

# Drum entry (ADR-0035): a bass drum, a closed hi-hat and a snare on the first
# beat, the hi-hat toggled off from its lane, then a snare on the second beat.
set(ELARA_CLI_DRUMS "${CMAKE_CURRENT_BINARY_DIR}/cli-drums.elara")
add_test(NAME cli.edit_types_drums
  COMMAND elara-cli --json edit --out "${ELARA_CLI_DRUMS}" "add-track drum-kit" "append-measures 1"
    "caret 0 0 0" "drum 36" "drum 42" "drum 38" "caret 0 0 0 2" drum right "drum 38")
set_tests_properties(cli.edit_types_drums PROPERTIES
  FIXTURES_SETUP cli_drums
  PASS_REGULAR_EXPRESSION "\"caret\":{\"track\":0,\"staff\":0,\"measure\":0,\"voice\":0,\"beat\":1,\"string\":8,\"freeSlot\":false}")
add_test(NAME cli.dump_drums COMMAND elara-cli --json dump "${ELARA_CLI_DRUMS}")
set_tests_properties(cli.dump_drums PROPERTIES
  FIXTURES_REQUIRED cli_drums
  PASS_REGULAR_EXPRESSION "\"measures\":\\[\\[\\[{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"D2\"},{\"pitch\":\"C2\"}\\]},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"D2\"}\\]}\\]\\]\\]")
add_test(NAME cli.edit_rejects_drum_on_guitar
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" drum)
add_test(NAME cli.edit_rejects_drum_without_lane
  COMMAND elara-cli edit "add-track drum-kit" "append-measures 1" "drum 56")
set_tests_properties(cli.edit_rejects_drum_on_guitar PROPERTIES
  PASS_REGULAR_EXPRESSION "refused: needs-drums")
set_tests_properties(cli.edit_rejects_drum_without_lane PROPERTIES
  PASS_REGULAR_EXPRESSION "drum: no lane for key 56")

# Note effects (ADR-0037): palm mute and let ring on fret 5, let ring off again;
# a tie on fret 7 after it takes fret 5; a natural harmonic on fret 12.
set(ELARA_CLI_EFFECTS "${CMAKE_CURRENT_BINARY_DIR}/cli-effects.elara")
add_test(NAME cli.edit_toggles_effects
  COMMAND elara-cli --json edit --out "${ELARA_CLI_EFFECTS}" "add-track electric-guitar" "append-measures 1"
    "caret 0 0 0 3" "fret 5" "effect palm-mute" "effect let-ring" "effect let-ring"
    right "fret 7" "effect tie" right "fret 12" "effect harmonic")
set_tests_properties(cli.edit_toggles_effects PROPERTIES
  FIXTURES_SETUP cli_effects
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":10,\"next\":\"Change effect\"}")
add_test(NAME cli.dump_effects COMMAND elara-cli --json dump "${ELARA_CLI_EFFECTS}")
set_tests_properties(cli.dump_effects PROPERTIES
  FIXTURES_REQUIRED cli_effects
  PASS_REGULAR_EXPRESSION "\"notes\":\\[{\"pitch\":\"C4\",\"string\":3,\"fret\":5,\"effects\":{\"palmMute\":true}}\\]},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"C4\",\"string\":3,\"fret\":5,\"effects\":{\"tiedFromPrevious\":true}}\\]},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"G4\",\"string\":3,\"fret\":12,\"effects\":{\"harmonic\":{\"kind\":\"natural\"")
add_test(NAME cli.edit_rejects_unknown_effect
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "fret 5" "effect wah")
add_test(NAME cli.edit_rejects_tie_without_note
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "fret 5" "effect tie")
set_tests_properties(cli.edit_rejects_unknown_effect PROPERTIES
  PASS_REGULAR_EXPRESSION "not an effect: wah")
set_tests_properties(cli.edit_rejects_tie_without_note PROPERTIES
  PASS_REGULAR_EXPRESSION "refused: no-note-to-tie")

# Bends of any form (ADR-0055): a half-step bend and release on fret 7, then a
# pre-bend of a step and a half on fret 9, taken off and put back by undo.
set(ELARA_CLI_BENDS "${CMAKE_CURRENT_BINARY_DIR}/cli-bends.elara")
add_test(NAME cli.edit_sets_bend
  COMMAND elara-cli --json edit --out "${ELARA_CLI_BENDS}" "add-track electric-guitar" "append-measures 1"
    "caret 0 0 0 3" "fret 7" "bend release 100" right "fret 9" "bend pre-bend 300" "bend none" undo)
set_tests_properties(cli.edit_sets_bend PROPERTIES
  FIXTURES_SETUP cli_bends
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":6,\"next\":\"Change bend\"}")
add_test(NAME cli.dump_bends COMMAND elara-cli --json dump "${ELARA_CLI_BENDS}")
set_tests_properties(cli.dump_bends PROPERTIES
  FIXTURES_REQUIRED cli_bends
  PASS_REGULAR_EXPRESSION "\"fret\":7,\"effects\":{\"bend\":\\[\\[0,0\\],\\[33,100\\],\\[66,100\\],\\[100,0\\]\\]}}\\]},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"[A-G][#b]?[0-9]\",\"string\":3,\"fret\":9,\"effects\":{\"bend\":\\[\\[0,300\\],\\[100,300\\]\\]}}")
add_test(NAME cli.edit_rejects_unknown_bend
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "fret 5" "bend wobble")
add_test(NAME cli.edit_rejects_flat_bend
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "fret 5" "bend bend 0")
set_tests_properties(cli.edit_rejects_unknown_bend PROPERTIES
  PASS_REGULAR_EXPRESSION "not a bend form: wobble")
set_tests_properties(cli.edit_rejects_flat_bend PROPERTIES
  PASS_REGULAR_EXPRESSION "bendCurve: the bend must go up by 1 to 2400 cents")

# Beat effects (ADR-0056): a chord strummed down, then fret 9 tremolo-picked
# at sixteenths with an up stroke; the strum taken off and put back by undo.
set(ELARA_CLI_BEAT_EFFECTS "${CMAKE_CURRENT_BINARY_DIR}/cli-beat-effects.elara")
add_test(NAME cli.edit_sets_beat_effects
  COMMAND elara-cli --json edit --out "${ELARA_CLI_BEAT_EFFECTS}" "add-track electric-guitar"
    "append-measures 1" "caret 0 0 0 2" "fret 5" "caret 0 0 0 3" "fret 7" "strum down"
    right "fret 9" "tremolo 16" "pick up" "caret 0 0 0 2" "strum none" undo)
set_tests_properties(cli.edit_sets_beat_effects PROPERTIES
  FIXTURES_SETUP cli_beat_effects
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":8,\"next\":\"Change beat effects\"}")
add_test(NAME cli.dump_beat_effects COMMAND elara-cli --json dump "${ELARA_CLI_BEAT_EFFECTS}")
set_tests_properties(cli.dump_beat_effects PROPERTIES
  FIXTURES_REQUIRED cli_beat_effects
  PASS_REGULAR_EXPRESSION "\"effects\":{\"strum\":\"down\"}},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"[A-G][#b]?[0-9]\",\"string\":3,\"fret\":9}\\],\"effects\":{\"pickStroke\":\"up\",\"tremoloPicking\":\"16\"}}")
add_test(NAME cli.edit_rejects_unknown_strum
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "fret 5" "strum sideways")
add_test(NAME cli.edit_rejects_unknown_tremolo
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "fret 5" "tremolo 12")
set_tests_properties(cli.edit_rejects_unknown_strum PROPERTIES
  PASS_REGULAR_EXPRESSION "strum: down, up or none, not sideways")
set_tests_properties(cli.edit_rejects_unknown_tremolo PROPERTIES
  PASS_REGULAR_EXPRESSION "tremolo: 8, 16, 32 or none, not 12")

# Whammy bar and bass techniques (ADR-0060): fret 5 dips 300 cents and is
# slapped; fret 7 pulls up 100 cents and returns, and is popped, and taking the
# pop off is undone.
set(ELARA_CLI_WHAMMY "${CMAKE_CURRENT_BINARY_DIR}/cli-whammy.elara")
add_test(NAME cli.edit_sets_whammy_and_bass
  COMMAND elara-cli --json edit --out "${ELARA_CLI_WHAMMY}" "add-track electric-bass"
    "append-measures 1" "fret 5" "whammy dip -300" "bass slap" right "fret 7" "whammy dive"
    "bass pop" "whammy return 100" "bass none" undo)
set_tests_properties(cli.edit_sets_whammy_and_bass PROPERTIES
  FIXTURES_SETUP cli_whammy
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":9,\"next\":\"Change beat effects\"}")
add_test(NAME cli.dump_whammy_and_bass COMMAND elara-cli --json dump "${ELARA_CLI_WHAMMY}")
set_tests_properties(cli.dump_whammy_and_bass PROPERTIES
  FIXTURES_REQUIRED cli_whammy
  PASS_REGULAR_EXPRESSION "\"fret\":5}\\],\"effects\":{\"whammyBar\":\\[\\[0,0\\],\\[33,-300\\],\\[66,-300\\],\\[100,0\\]\\],\"bassTechnique\":\"slap\"}}.*\"fret\":7}\\],\"effects\":{\"whammyBar\":\\[\\[0,100\\],\\[50,100\\],\\[100,0\\]\\],\"bassTechnique\":\"pop\"}}")
add_test(NAME cli.edit_rejects_unknown_whammy
  COMMAND elara-cli edit "add-track electric-bass" "append-measures 1" "fret 5" "whammy wobble")
add_test(NAME cli.edit_rejects_whammy_of_nothing
  COMMAND elara-cli edit "add-track electric-bass" "append-measures 1" "fret 5" "whammy dive 0")
add_test(NAME cli.edit_rejects_unknown_bass_technique
  COMMAND elara-cli edit "add-track electric-bass" "append-measures 1" "fret 5" "bass thumb")
set_tests_properties(cli.edit_rejects_unknown_whammy PROPERTIES
  PASS_REGULAR_EXPRESSION "not a whammy-bar form: wobble")
set_tests_properties(cli.edit_rejects_whammy_of_nothing PROPERTIES
  PASS_REGULAR_EXPRESSION "whammyCurve: the bar must go 1 to 2400 cents down or up")
set_tests_properties(cli.edit_rejects_unknown_bass_technique PROPERTIES
  PASS_REGULAR_EXPRESSION "bass: none, tap, slap, pop, not thumb")

# Hairpins at the caret (ADR-0078): the first two beats get a crescendo, the
# third a diminuendo that undo takes back.
set(ELARA_CLI_HAIRPINS "${CMAKE_CURRENT_BINARY_DIR}/cli-hairpins.elara")
add_test(NAME cli.edit_sets_hairpins
  COMMAND elara-cli --json edit --out "${ELARA_CLI_HAIRPINS}" "add-track piano"
    "append-measures 1" "pitch C" "hairpin crescendo" right "pitch D" "hairpin crescendo"
    right "pitch E" "hairpin diminuendo" "hairpin none" undo)
set_tests_properties(cli.edit_sets_hairpins PROPERTIES
  FIXTURES_SETUP cli_hairpins
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Change beat effects\"}")
add_test(NAME cli.dump_hairpins COMMAND elara-cli --json dump "${ELARA_CLI_HAIRPINS}")
set_tests_properties(cli.dump_hairpins PROPERTIES
  FIXTURES_REQUIRED cli_hairpins
  PASS_REGULAR_EXPRESSION "\"C5\"}\],\"effects\":{\"hairpin\":\"crescendo\"}}.*\"D5\"}\],\"effects\":{\"hairpin\":\"crescendo\"}}.*\"E5\"}\],\"effects\":{\"hairpin\":\"diminuendo\"}}")
# Chord symbols typed at the caret (ADR-0080): two frets make the diagram of
# Em; G7 over a single note has none, and goes again.
set(ELARA_CLI_CHORDS "${CMAKE_CURRENT_BINARY_DIR}/cli-chords.elara")
add_test(NAME cli.edit_names_chords
  COMMAND elara-cli --json edit --out "${ELARA_CLI_CHORDS}" "add-track electric-guitar"
    "append-measures 1" "caret 0 0 0 5" "fret 2" "caret 0 0 0 4" "fret 2" "chord Em" right
    "fret 3" "chord G7" "chord none")
set_tests_properties(cli.edit_names_chords PROPERTIES
  FIXTURES_SETUP cli_chords
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Remove chord symbol\"}")
add_test(NAME cli.dump_chords COMMAND elara-cli --json dump "${ELARA_CLI_CHORDS}")
set_tests_properties(cli.dump_chords PROPERTIES
  FIXTURES_REQUIRED cli_chords
  PASS_REGULAR_EXPRESSION "\"chord\":{\"name\":\"Em\",\"diagram\":{\"firstFret\":1,\"frets\":\\[-1,-1,-1,2,2,-1\\]}}"
  FAIL_REGULAR_EXPRESSION "G7")
# Transposing moves chord symbols with the notes (ADR-0080): Em/B up a whole
# tone in C major is F#m/C#, its diagram two frets higher.
set(ELARA_CLI_CHORDS_UP "${CMAKE_CURRENT_BINARY_DIR}/cli-chords-up.elara")
add_test(NAME cli.edit_transposes_chords
  COMMAND elara-cli --json edit --out "${ELARA_CLI_CHORDS_UP}" "add-track electric-guitar"
    "append-measures 1" "caret 0 0 0 5" "fret 2" "caret 0 0 0 4" "fret 2" "chord Em/B"
    "transpose 2")
set_tests_properties(cli.edit_transposes_chords PROPERTIES
  FIXTURES_SETUP cli_chords_up
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Transpose\"}")
add_test(NAME cli.dump_transposed_chords COMMAND elara-cli --json dump "${ELARA_CLI_CHORDS_UP}")
set_tests_properties(cli.dump_transposed_chords PROPERTIES
  FIXTURES_REQUIRED cli_chords_up
  PASS_REGULAR_EXPRESSION "\"chord\":{\"name\":\"F#m/C#\",\"diagram\":{\"firstFret\":1,\"frets\":\\[-1,-1,-1,4,4,-1\\]}}")
# Beat text typed at the caret (ADR-0081): words with spaces over a note; a
# second text over the next beat goes again.
set(ELARA_CLI_TEXT "${CMAKE_CURRENT_BINARY_DIR}/cli-text.elara")
add_test(NAME cli.edit_writes_text
  COMMAND elara-cli --json edit --out "${ELARA_CLI_TEXT}" "add-track electric-guitar"
    "append-measures 1" "caret 0 0 0 5" "fret 2" "text let it ring" right "fret 3"
    "text solo" "text none")
set_tests_properties(cli.edit_writes_text PROPERTIES
  FIXTURES_SETUP cli_text
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Remove beat text\"}")
add_test(NAME cli.dump_text COMMAND elara-cli --json dump "${ELARA_CLI_TEXT}")
set_tests_properties(cli.dump_text PROPERTIES
  FIXTURES_REQUIRED cli_text
  PASS_REGULAR_EXPRESSION "\"text\":\"let it ring\""
  FAIL_REGULAR_EXPRESSION "solo")
# Lyrics typed as text (ADR-0084): a word over two notes with a blank note
# before it and the last syllable held, a second verse one syllable too long;
# then both verses taken away.
set(ELARA_CLI_LYRICS "${CMAKE_CURRENT_BINARY_DIR}/cli-lyrics.elara")
add_test(NAME cli.edit_types_lyrics
  COMMAND elara-cli --json edit --out "${ELARA_CLI_LYRICS}" "add-track electric-guitar"
    "append-measures 1" "caret 0 0 0 5" "fret 2" right "fret 3" right "fret 5" right "fret 7"
    "lyrics 0 0 Sing  a-long_" "lyrics 1 0 oh oh oh oh oh")
set_tests_properties(cli.edit_types_lyrics PROPERTIES
  FIXTURES_SETUP cli_lyrics
  PASS_REGULAR_EXPRESSION "lyrics: 1 syllable.s. after the last note dropped")
add_test(NAME cli.dump_lyrics COMMAND elara-cli --json dump "${ELARA_CLI_LYRICS}")
set_tests_properties(cli.dump_lyrics PROPERTIES
  FIXTURES_REQUIRED cli_lyrics
  PASS_REGULAR_EXPRESSION "\"lyrics\":\\[\"Sing\",\"oh\"\\].*\"lyrics\":\\[\"\",\"oh\"\\].*\"lyrics\":\\[\"a-\",\"oh\"\\].*\"lyrics\":\\[\"long_\",\"oh\"\\]")
add_test(NAME cli.edit_removes_lyrics
  COMMAND elara-cli --json edit --in "${ELARA_CLI_LYRICS}" "lyrics 0 none" "lyrics 1 none")
set_tests_properties(cli.edit_removes_lyrics PROPERTIES
  FIXTURES_REQUIRED cli_lyrics
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":2,\"next\":\"Remove lyrics\"}")
# Grace notes typed at the caret (ADR-0079): two on the 7th fret of the G
# string, then one on the next note taken off again.
set(ELARA_CLI_GRACES "${CMAKE_CURRENT_BINARY_DIR}/cli-graces.elara")
add_test(NAME cli.edit_adds_grace_notes
  COMMAND elara-cli --json edit --out "${ELARA_CLI_GRACES}" "add-track electric-guitar"
    "append-measures 1" "caret 0 0 0 3" "fret 7" "grace -2" "grace -1 16 on" right "fret 5"
    "grace 2" "grace none")
set_tests_properties(cli.edit_adds_grace_notes PROPERTIES
  FIXTURES_SETUP cli_graces
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Remove grace notes\"}")
add_test(NAME cli.dump_grace_notes COMMAND elara-cli --json dump "${ELARA_CLI_GRACES}")
set_tests_properties(cli.dump_grace_notes PROPERTIES
  FIXTURES_REQUIRED cli_graces
  PASS_REGULAR_EXPRESSION "\"graces\":\\[{\"duration\":\"8\",\"notes\":\\[{[^}]*\"string\":3,\"fret\":5}\\]},{\"duration\":\"16\",\"notes\":\\[{[^}]*\"string\":3,\"fret\":6}\\],\"onBeat\":true}\\]")
add_test(NAME cli.edit_rejects_grace_off_the_neck
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "caret 0 0 0 3"
    "fret 1" "grace -2")
set_tests_properties(cli.edit_rejects_grace_off_the_neck PROPERTIES
  PASS_REGULAR_EXPRESSION "refused: off-the-neck")
# A note moved to another string keeps its pitch, and the caret follows it;
# the top string has no string above it.
set(ELARA_CLI_STRING "${CMAKE_CURRENT_BINARY_DIR}/cli-move-to-string.elara")
add_test(NAME cli.edit_moves_to_string
  COMMAND elara-cli --json edit --out "${ELARA_CLI_STRING}" "add-track electric-guitar"
    "append-measures 1" "caret 0 0 0 5" "fret 7" "string up")
set_tests_properties(cli.edit_moves_to_string PROPERTIES
  FIXTURES_SETUP cli_move_to_string
  PASS_REGULAR_EXPRESSION "\"string\":4,\"freeSlot\":false},\"input\":\"4\",\"undo\":{\"count\":[0-9]+,\"next\":\"Change string\"}")
add_test(NAME cli.dump_moved_to_string COMMAND elara-cli --json dump "${ELARA_CLI_STRING}")
set_tests_properties(cli.dump_moved_to_string PROPERTIES
  FIXTURES_REQUIRED cli_move_to_string
  PASS_REGULAR_EXPRESSION "\"notes\":\\[{\"pitch\":\"E3\",\"string\":4,\"fret\":2}\\]")
add_test(NAME cli.edit_string_refused
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "caret 0 0 0 1"
    "fret 0" "string up")
set_tests_properties(cli.edit_string_refused PROPERTIES
  PASS_REGULAR_EXPRESSION "refused: no-string")
add_test(NAME cli.edit_string_rejects_word
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "caret 0 0 0 1"
    "fret 0" "string sideways")
set_tests_properties(cli.edit_string_rejects_word PROPERTIES WILL_FAIL TRUE)
add_test(NAME cli.edit_rejects_unknown_hairpin
  COMMAND elara-cli edit "add-track piano" "append-measures 1" "pitch C" "hairpin swell")
set_tests_properties(cli.edit_rejects_unknown_hairpin PROPERTIES
  PASS_REGULAR_EXPRESSION "hairpin: none, crescendo, diminuendo, not swell")

# Fermatas at the caret (ADR-0085): a long one on the C, a short one on a rest,
# and a normal one on the E that undo takes back. The measure lasts 1.25 s
# longer: the C three times as long, the rest half as long again.
set(ELARA_CLI_FERMATAS "${CMAKE_CURRENT_BINARY_DIR}/cli-fermatas.elara")
add_test(NAME cli.edit_sets_fermatas
  COMMAND elara-cli --json edit --out "${ELARA_CLI_FERMATAS}" "add-track piano"
    "append-measures 1" "pitch C" "fermata long" right insert-rest "fermata short" right
    "pitch E" "fermata normal" undo)
set_tests_properties(cli.edit_sets_fermatas PROPERTIES
  FIXTURES_SETUP cli_fermatas
  PASS_REGULAR_EXPRESSION "\"redo\":{\"count\":1,\"next\":\"Change beat effects\"}")
add_test(NAME cli.dump_fermatas COMMAND elara-cli --json dump "${ELARA_CLI_FERMATAS}")
set_tests_properties(cli.dump_fermatas PROPERTIES
  FIXTURES_REQUIRED cli_fermatas
  PASS_REGULAR_EXPRESSION "\"C5\"}\],\"effects\":{\"fermata\":\"long\"}}.*{\"duration\":\"4\",\"effects\":{\"fermata\":\"short\"}}.*\"E5\"}\]}.*\"durationSeconds\":3\\.25,")
# Octave lines at the caret (ADR-0089): 8va on the C, 15mb on the D, 8vb on a
# rest, and 15ma on the E that undo takes back. Each is drawn as a mark, its
# dashes and a hook.
set(ELARA_CLI_OTTAVAS "${CMAKE_CURRENT_BINARY_DIR}/cli-ottavas.elara")
add_test(NAME cli.edit_sets_ottavas
  COMMAND elara-cli --json edit --out "${ELARA_CLI_OTTAVAS}" "add-track piano"
    "append-measures 1" "pitch C" "ottava 8va" right "pitch D" "ottava 15mb" right insert-rest
    "ottava 8vb" right "pitch E" "ottava 15ma" undo)
set_tests_properties(cli.edit_sets_ottavas PROPERTIES
  FIXTURES_SETUP cli_ottavas
  PASS_REGULAR_EXPRESSION "\"redo\":{\"count\":1,\"next\":\"Change beat effects\"}")
add_test(NAME cli.dump_ottavas COMMAND elara-cli --json dump "${ELARA_CLI_OTTAVAS}")
set_tests_properties(cli.dump_ottavas PROPERTIES
  FIXTURES_REQUIRED cli_ottavas
  PASS_REGULAR_EXPRESSION "\"C5\"}\],\"effects\":{\"ottava\":\"8va\"}}.*\"D5\"}\],\"effects\":{\"ottava\":\"15mb\"}}.*{\"duration\":\"4\",\"effects\":{\"ottava\":\"8vb\"}}.*\"E5\"}\]}")
add_test(NAME cli.render_ottavas COMMAND elara-cli --json render "${ELARA_CLI_OTTAVAS}")
set_tests_properties(cli.render_ottavas PROPERTIES
  FIXTURES_REQUIRED cli_ottavas
  PASS_REGULAR_EXPRESSION "\"octaveLine\":9[,}]")
add_test(NAME cli.edit_rejects_unknown_ottava
  COMMAND elara-cli edit "add-track piano" "append-measures 1" "pitch C" "ottava 22ma")
set_tests_properties(cli.edit_rejects_unknown_ottava PROPERTIES
  PASS_REGULAR_EXPRESSION "ottava: none, 8va, 8vb, 15ma, 15mb, not 22ma")
# Fingerings at the caret (ADR-0093): a piano's C-E-G fingered 1 3 5, drawn
# over the notes; a guitar's note fretted with the ring finger and plucked
# with i, the fingering small left of the notehead and i over it.
set(ELARA_CLI_FINGERINGS "${CMAKE_CURRENT_BINARY_DIR}/cli-fingerings.elara")
add_test(NAME cli.edit_sets_fingerings
  COMMAND elara-cli --json edit --out "${ELARA_CLI_FINGERINGS}" "add-track piano"
    "append-measures 1" "pitch C" "pitch E add" "pitch G add" "fingering 1 3 5")
set_tests_properties(cli.edit_sets_fingerings PROPERTIES
  FIXTURES_SETUP cli_fingerings
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Change fingering\"}")
add_test(NAME cli.dump_fingerings COMMAND elara-cli --json dump "${ELARA_CLI_FINGERINGS}")
set_tests_properties(cli.dump_fingerings PROPERTIES
  FIXTURES_REQUIRED cli_fingerings
  PASS_REGULAR_EXPRESSION "\"fingering\":\"little\".*\"fingering\":\"middle\".*\"fingering\":\"thumb\"")
add_test(NAME cli.render_fingerings COMMAND elara-cli --json render "${ELARA_CLI_FINGERINGS}")
set_tests_properties(cli.render_fingerings PROPERTIES
  FIXTURES_REQUIRED cli_fingerings
  PASS_REGULAR_EXPRESSION "\"fingering\":3[,}]")
set(ELARA_CLI_PLUCKS "${CMAKE_CURRENT_BINARY_DIR}/cli-plucks.elara")
add_test(NAME cli.edit_sets_plucks
  COMMAND elara-cli --json edit --out "${ELARA_CLI_PLUCKS}" "add-track electric-guitar"
    "append-measures 1" "caret 0 0 0 5" "fret 3" "fingering 3" "pluck i")
set_tests_properties(cli.edit_sets_plucks PROPERTIES
  FIXTURES_SETUP cli_plucks
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Change plucking finger\"}")
add_test(NAME cli.render_plucks COMMAND elara-cli --json render "${ELARA_CLI_PLUCKS}")
set_tests_properties(cli.render_plucks PROPERTIES
  FIXTURES_REQUIRED cli_plucks
  PASS_REGULAR_EXPRESSION "\"fingering\":2[,}]")
add_test(NAME cli.edit_rejects_a_sixth_finger
  COMMAND elara-cli edit "add-track piano" "append-measures 1" "pitch C" "fingering 6")
set_tests_properties(cli.edit_rejects_a_sixth_finger PROPERTIES
  PASS_REGULAR_EXPRESSION "not a finger: 6")
add_test(NAME cli.edit_rejects_pluck_without_strings
  COMMAND elara-cli edit "add-track piano" "append-measures 1" "pitch C" "pluck i")
set_tests_properties(cli.edit_rejects_pluck_without_strings PROPERTIES
  PASS_REGULAR_EXPRESSION "refused: needs-strings")
# The sustain pedal at the caret (ADR-0092): down on the C, the D and a rest,
# changed on the E. Drawn as "Ped.", its line broken by the notch, and the hook.
set(ELARA_CLI_PEDALS "${CMAKE_CURRENT_BINARY_DIR}/cli-pedals.elara")
add_test(NAME cli.edit_sets_pedals
  COMMAND elara-cli --json edit --out "${ELARA_CLI_PEDALS}" "add-track piano"
    "append-measures 1" "pitch C" "pedal down" right "pitch D" "pedal down" right insert-rest
    "pedal down" right "pitch E" "pedal change")
set_tests_properties(cli.edit_sets_pedals PROPERTIES
  FIXTURES_SETUP cli_pedals
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Change beat effects\"}")
add_test(NAME cli.dump_pedals COMMAND elara-cli --json dump "${ELARA_CLI_PEDALS}")
set_tests_properties(cli.dump_pedals PROPERTIES
  FIXTURES_REQUIRED cli_pedals
  PASS_REGULAR_EXPRESSION "\"C5\"}\],\"effects\":{\"pedal\":\"down\"}}.*\"D5\"}\],\"effects\":{\"pedal\":\"down\"}}.*{\"duration\":\"4\",\"effects\":{\"pedal\":\"down\"}}.*\"E5\"}\],\"effects\":{\"pedal\":\"change\"}}")
add_test(NAME cli.render_pedals COMMAND elara-cli --json render "${ELARA_CLI_PEDALS}")
set_tests_properties(cli.render_pedals PROPERTIES
  FIXTURES_REQUIRED cli_pedals
  PASS_REGULAR_EXPRESSION "\"pedal\":6[,}]")
add_test(NAME cli.edit_rejects_unknown_pedal
  COMMAND elara-cli edit "add-track piano" "append-measures 1" "pitch C" "pedal half")
set_tests_properties(cli.edit_rejects_unknown_pedal PROPERTIES
  PASS_REGULAR_EXPRESSION "pedal: none, down, change, not half")
# Slurs at the caret (ADR-0086): the C slurred to the D, the E's slur undone.
set(ELARA_CLI_SLURS "${CMAKE_CURRENT_BINARY_DIR}/cli-slurs.elara")
add_test(NAME cli.edit_sets_slurs
  COMMAND elara-cli --json edit --out "${ELARA_CLI_SLURS}" "add-track piano"
    "append-measures 1" "pitch C" "slur on" right "pitch D" right "pitch E" "slur on" undo)
set_tests_properties(cli.edit_sets_slurs PROPERTIES
  FIXTURES_SETUP cli_slurs
  PASS_REGULAR_EXPRESSION "\"redo\":{\"count\":1,\"next\":\"Change beat effects\"}")
add_test(NAME cli.dump_slurs COMMAND elara-cli --json dump "${ELARA_CLI_SLURS}")
set_tests_properties(cli.dump_slurs PROPERTIES
  FIXTURES_REQUIRED cli_slurs
  PASS_REGULAR_EXPRESSION "\"C5\"}\\],\"effects\":{\"slur\":true}},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"D5\"}\\]},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"E5\"}\\]}")
add_test(NAME cli.edit_rejects_unknown_slur
  COMMAND elara-cli edit "add-track piano" "append-measures 1" "pitch C" "slur maybe")
set_tests_properties(cli.edit_rejects_unknown_slur PROPERTIES
  PASS_REGULAR_EXPRESSION "slur: none, on, not maybe")
# Tenuto at the caret (ADR-0088): on the C, and with a staccato (portato) on
# the D, which plays three quarters of its length.
set(ELARA_CLI_TENUTO "${CMAKE_CURRENT_BINARY_DIR}/cli-tenuto.elara")
add_test(NAME cli.edit_toggles_tenuto
  COMMAND elara-cli --json edit --out "${ELARA_CLI_TENUTO}" "add-track piano"
    "append-measures 1" "pitch C" "effect tenuto" right "pitch D" "effect staccato"
    "effect tenuto")
set_tests_properties(cli.edit_toggles_tenuto PROPERTIES
  FIXTURES_SETUP cli_tenuto
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Change effect\"}")
add_test(NAME cli.dump_tenuto COMMAND elara-cli --json dump "${ELARA_CLI_TENUTO}")
set_tests_properties(cli.dump_tenuto PROPERTIES
  FIXTURES_REQUIRED cli_tenuto
  PASS_REGULAR_EXPRESSION "\"C5\",\"effects\":{\"tenuto\":true}}.*\"D5\",\"effects\":{\"staccato\":true,\"tenuto\":true}}")
# Breaks after the caret's beat (ADR-0095): a breath mark after the C, a
# caesura after the D, both drawn as articulations.
set(ELARA_CLI_BREATHS "${CMAKE_CURRENT_BINARY_DIR}/cli-breaths.elara")
add_test(NAME cli.edit_sets_breaths
  COMMAND elara-cli --json edit --out "${ELARA_CLI_BREATHS}" "add-track flute"
    "append-measures 1" "pitch C" "breath comma" right "pitch D" "breath caesura")
set_tests_properties(cli.edit_sets_breaths PROPERTIES
  FIXTURES_SETUP cli_breaths
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Change beat effects\"}")
add_test(NAME cli.dump_breaths COMMAND elara-cli --json dump "${ELARA_CLI_BREATHS}")
set_tests_properties(cli.dump_breaths PROPERTIES
  FIXTURES_REQUIRED cli_breaths
  PASS_REGULAR_EXPRESSION "\"breath\":\"comma\".*\"breath\":\"caesura\"")
add_test(NAME cli.render_breaths COMMAND elara-cli --json render "${ELARA_CLI_BREATHS}")
set_tests_properties(cli.render_breaths PROPERTIES
  FIXTURES_REQUIRED cli_breaths
  PASS_REGULAR_EXPRESSION "\"articulation\":2[,}]")
add_test(NAME cli.edit_rejects_unknown_breath
  COMMAND elara-cli edit "add-track flute" "append-measures 1" "pitch C" "breath gasp")
set_tests_properties(cli.edit_rejects_unknown_breath PROPERTIES
  PASS_REGULAR_EXPRESSION "breath: none, comma, caesura, not gasp")
# Staccatissimo at the caret (ADR-0094): on the C, and in the place of the
# staccato on the D.
set(ELARA_CLI_STACCATISSIMO "${CMAKE_CURRENT_BINARY_DIR}/cli-staccatissimo.elara")
add_test(NAME cli.edit_toggles_staccatissimo
  COMMAND elara-cli --json edit --out "${ELARA_CLI_STACCATISSIMO}" "add-track piano"
    "append-measures 1" "pitch C" "effect staccatissimo" right "pitch D" "effect staccato"
    "effect staccatissimo")
set_tests_properties(cli.edit_toggles_staccatissimo PROPERTIES
  FIXTURES_SETUP cli_staccatissimo
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Change effect\"}")
add_test(NAME cli.dump_staccatissimo COMMAND elara-cli --json dump "${ELARA_CLI_STACCATISSIMO}")
set_tests_properties(cli.dump_staccatissimo PROPERTIES
  FIXTURES_REQUIRED cli_staccatissimo
  PASS_REGULAR_EXPRESSION "\"C5\",\"effects\":{\"staccatissimo\":true}}.*\"D5\",\"effects\":{\"staccatissimo\":true}}")
# Clef changes at the caret (ADR-0087): a flute down to the bass clef, its
# first note name then near the bass staff's middle line; a guitar keeps its
# octave; the tenor clef undone.
set(ELARA_CLI_CLEFS "${CMAKE_CURRENT_BINARY_DIR}/cli-clefs.elara")
add_test(NAME cli.edit_changes_clefs
  COMMAND elara-cli --json edit --out "${ELARA_CLI_CLEFS}" "add-track flute"
    "add-track electric-guitar" "append-measures 3" "caret 0 1 0" "clef bass" "pitch C"
    "caret 1 1 0" "clef bass" "caret 1 2 0" "clef tenor" undo)
set_tests_properties(cli.edit_changes_clefs PROPERTIES
  FIXTURES_SETUP cli_clefs
  PASS_REGULAR_EXPRESSION "\"redo\":{\"count\":1,\"next\":\"Change clef\"}")
add_test(NAME cli.dump_clefs COMMAND elara-cli --json dump "${ELARA_CLI_CLEFS}")
set_tests_properties(cli.dump_clefs PROPERTIES
  FIXTURES_REQUIRED cli_clefs
  PASS_REGULAR_EXPRESSION "\"clef\":\"treble\",\"clefs\":\\[{\"measure\":1,\"clef\":\"bass\"}\\].*\"C3\".*\"clef\":\"treble-8vb\",.*\"clefs\":\\[{\"measure\":1,\"clef\":\"bass-8vb\"}\\]"
  FAIL_REGULAR_EXPRESSION "tenor")
# Measure repeats at the caret (ADR-0102): measure 1 repeats measure 0,
# measures 3 and 4 repeat 1 and 2; then the two-measure sign is written out
# and undone, and measure 0 refuses a sign.
set(ELARA_CLI_SIMILE_EDIT "${CMAKE_CURRENT_BINARY_DIR}/cli-simile-edit.elara")
add_test(NAME cli.edit_sets_measure_repeats
  COMMAND elara-cli --json edit --out "${ELARA_CLI_SIMILE_EDIT}" "add-track electric-guitar"
    "append-measures 5" "fret 3" "caret 0 1 0" "simile 1" "caret 0 2 0" "fret 5"
    "caret 0 3 0" "simile 2" "simile none" undo "caret 0 0 0" "simile 1")
set_tests_properties(cli.edit_sets_measure_repeats PROPERTIES
  FIXTURES_SETUP cli_simile_edit
  PASS_REGULAR_EXPRESSION "\"redo\":{\"count\":1,\"next\":\"Write out measure repeat\"}")
add_test(NAME cli.dump_measure_repeats COMMAND elara-cli --json dump "${ELARA_CLI_SIMILE_EDIT}")
set_tests_properties(cli.dump_measure_repeats PROPERTIES
  FIXTURES_REQUIRED cli_simile_edit
  PASS_REGULAR_EXPRESSION "\"repeats\":\\[{\"measure\":1,\"repeat\":\"one\"},{\"measure\":3,\"repeat\":\"two-first\"},{\"measure\":4,\"repeat\":\"two-second\"}\\]")
add_test(NAME cli.sequence_measure_repeats COMMAND elara-cli sequence "${ELARA_CLI_SIMILE_EDIT}")
set_tests_properties(cli.sequence_measure_repeats PROPERTIES
  FIXTURES_REQUIRED cli_simile_edit
  PASS_REGULAR_EXPRESSION "5 measures, 5 notes")
add_test(NAME cli.edit_rejects_long_measure_repeats
  COMMAND elara-cli edit "add-track piano" "append-measures 4" "caret 0 3 0" "simile 3")
set_tests_properties(cli.edit_rejects_long_measure_repeats PROPERTIES
  PASS_REGULAR_EXPRESSION "a measure repeat repeats one or two measures")
add_test(NAME cli.edit_rejects_percussion_clef
  COMMAND elara-cli edit "add-track piano" "append-measures 1" "clef percussion")
set_tests_properties(cli.edit_rejects_percussion_clef PROPERTIES
  PASS_REGULAR_EXPRESSION "clef: treble, treble-8vb, bass, bass-8vb, alto, tenor, not percussion")
add_test(NAME cli.edit_rejects_unknown_fermata
  COMMAND elara-cli edit "add-track piano" "append-measures 1" "pitch C" "fermata endless")
set_tests_properties(cli.edit_rejects_unknown_fermata PROPERTIES
  PASS_REGULAR_EXPRESSION "fermata: none, short, normal, long, not endless")

# Kinds of note effects at the caret (ADR-0058): fret 12 gets an artificial
# harmonic, wide vibrato, a marcato and slides in from below and out downwards;
# fret 7 a natural harmonic, then a pinch harmonic that undo takes back.
set(ELARA_CLI_EFFECT_KINDS "${CMAKE_CURRENT_BINARY_DIR}/cli-effect-kinds.elara")
add_test(NAME cli.edit_sets_effect_kinds
  COMMAND elara-cli --json edit --out "${ELARA_CLI_EFFECT_KINDS}" "add-track electric-guitar"
    "append-measures 1" "fret 12" "harmonic artificial" "vibrato wide" "accent marcato"
    "slide-in from-below" "slide-out downwards" right "fret 7" "harmonic natural"
    "harmonic pinch" undo)
set_tests_properties(cli.edit_sets_effect_kinds PROPERTIES
  FIXTURES_SETUP cli_effect_kinds
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":10,\"next\":\"Change harmonic\"}")
add_test(NAME cli.dump_effect_kinds COMMAND elara-cli --json dump "${ELARA_CLI_EFFECT_KINDS}")
set_tests_properties(cli.dump_effect_kinds PROPERTIES
  FIXTURES_REQUIRED cli_effect_kinds
  PASS_REGULAR_EXPRESSION "\"string\":1,\"fret\":12,\"effects\":{\"harmonic\":{\"kind\":\"artificial\",\"fret\":12},\"slideIn\":\"from-below\",\"slideOut\":\"downwards\",\"vibrato\":\"wide\",\"accent\":\"marcato\"}}.*\"string\":1,\"fret\":7,\"effects\":{\"harmonic\":{\"kind\":\"natural\",\"fret\":7}}")
# Trills at the caret (ADR-0090): in D major the E trills with F# by the
# key, the G down two semitones in sixty-fourths, and the A's trill comes off.
set(ELARA_CLI_TRILLS "${CMAKE_CURRENT_BINARY_DIR}/cli-trills.elara")
add_test(NAME cli.edit_sets_trills
  COMMAND elara-cli --json edit --out "${ELARA_CLI_TRILLS}" "add-track piano"
    "append-measures 1" "key 0 D major" "pitch E" "trill on" right "pitch G" "trill -2 64" right
    "pitch A" "trill on 16" "trill none")
set_tests_properties(cli.edit_sets_trills PROPERTIES
  FIXTURES_SETUP cli_trills
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Change trill\"}")
add_test(NAME cli.dump_trills COMMAND elara-cli --json dump "${ELARA_CLI_TRILLS}")
set_tests_properties(cli.dump_trills PROPERTIES
  FIXTURES_REQUIRED cli_trills
  PASS_REGULAR_EXPRESSION "\"E5\",\"effects\":{\"trill\":{\"semitones\":2,\"speed\":\"32\"}}}.*\"G5\",\"effects\":{\"trill\":{\"semitones\":-2,\"speed\":\"64\"}}}.*\"A5\"}\\]")
add_test(NAME cli.render_trills COMMAND elara-cli --json render "${ELARA_CLI_TRILLS}")
set_tests_properties(cli.render_trills PROPERTIES
  FIXTURES_REQUIRED cli_trills
  PASS_REGULAR_EXPRESSION "\"ornament\":[1-9]")
# Mordents and turns at the caret (ADR-0091): a mordent on the E, an upper
# mordent on the F, and the G's turn changed to an inverted turn.
set(ELARA_CLI_ORNAMENTS "${CMAKE_CURRENT_BINARY_DIR}/cli-ornaments.elara")
add_test(NAME cli.edit_sets_ornaments
  COMMAND elara-cli --json edit --out "${ELARA_CLI_ORNAMENTS}" "add-track piano"
    "append-measures 1" "pitch E" "ornament mordent" right "pitch F" "ornament upper-mordent"
    right "pitch G" "ornament turn" "ornament inverted-turn")
set_tests_properties(cli.edit_sets_ornaments PROPERTIES
  FIXTURES_SETUP cli_ornaments
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Change ornament\"}")
add_test(NAME cli.dump_ornaments COMMAND elara-cli --json dump "${ELARA_CLI_ORNAMENTS}")
set_tests_properties(cli.dump_ornaments PROPERTIES
  FIXTURES_REQUIRED cli_ornaments
  PASS_REGULAR_EXPRESSION "\"E5\",\"effects\":{\"ornament\":\"mordent\"}}.*\"F5\",\"effects\":{\"ornament\":\"upper-mordent\"}}.*\"G5\",\"effects\":{\"ornament\":\"inverted-turn\"}}")
add_test(NAME cli.render_ornaments COMMAND elara-cli --json render "${ELARA_CLI_ORNAMENTS}")
set_tests_properties(cli.render_ornaments PROPERTIES
  FIXTURES_REQUIRED cli_ornaments
  PASS_REGULAR_EXPRESSION "\"ornament\":3[,}]")
add_test(NAME cli.edit_rejects_unknown_ornament
  COMMAND elara-cli edit "add-track piano" "append-measures 1" "pitch C" "ornament shake")
set_tests_properties(cli.edit_rejects_unknown_ornament PROPERTIES
  PASS_REGULAR_EXPRESSION "ornament: none, mordent, upper-mordent, turn, inverted-turn, not shake")
add_test(NAME cli.edit_rejects_trill_past_an_octave
  COMMAND elara-cli edit "add-track piano" "append-measures 1" "pitch C" "trill 13")
add_test(NAME cli.edit_rejects_unknown_trill_speed
  COMMAND elara-cli edit "add-track piano" "append-measures 1" "pitch C" "trill on 128")
set_tests_properties(cli.edit_rejects_trill_past_an_octave PROPERTIES
  PASS_REGULAR_EXPRESSION "trill: on, none or 1 to 12 semitones up or down, not 13")
set_tests_properties(cli.edit_rejects_unknown_trill_speed PROPERTIES
  PASS_REGULAR_EXPRESSION "trill: 16, 32 or 64, not 128")
add_test(NAME cli.edit_rejects_unknown_vibrato
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "fret 5" "vibrato huge")
add_test(NAME cli.edit_rejects_natural_harmonic_off_node
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "fret 6"
    "harmonic natural")
set_tests_properties(cli.edit_rejects_unknown_vibrato PROPERTIES
  PASS_REGULAR_EXPRESSION "vibrato: none, slight, wide, not huge")
set_tests_properties(cli.edit_rejects_natural_harmonic_off_node PROPERTIES
  PASS_REGULAR_EXPRESSION "refused: no-natural-harmonic")

# Dynamics at the caret (ADR-0047): f from the second note holds to the end,
# and a note typed after it is f too.
set(ELARA_CLI_DYNAMICS "${CMAKE_CURRENT_BINARY_DIR}/cli-dynamics.elara")
add_test(NAME cli.edit_sets_dynamic
  COMMAND elara-cli --json edit --out "${ELARA_CLI_DYNAMICS}" "add-track flute" "append-measures 1"
    "pitch C" right "pitch D" right "pitch E" "caret 0 0 1" "dynamic f" "caret 0 0 3" "pitch F")
set_tests_properties(cli.edit_sets_dynamic PROPERTIES
  FIXTURES_SETUP cli_dynamics
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":7,\"next\":\"Enter note\"}")
add_test(NAME cli.dump_dynamics COMMAND elara-cli --json dump "${ELARA_CLI_DYNAMICS}")
set_tests_properties(cli.dump_dynamics PROPERTIES
  FIXTURES_REQUIRED cli_dynamics
  PASS_REGULAR_EXPRESSION "{\"pitch\":\"C5\"}\\]},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"D5\",\"effects\":{\"dynamic\":\"f\"}}\\]},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"E5\",\"effects\":{\"dynamic\":\"f\"}}\\]},{\"duration\":\"4\",\"notes\":\\[{\"pitch\":\"F5\",\"effects\":{\"dynamic\":\"f\"}}\\]}")
add_test(NAME cli.edit_rejects_unknown_dynamic
  COMMAND elara-cli edit "add-track flute" "append-measures 1" "pitch C" "dynamic loud")
set_tests_properties(cli.edit_rejects_unknown_dynamic PROPERTIES
  PASS_REGULAR_EXPRESSION "not a dynamic: loud")

add_test(NAME cli.edit_rejects_caret_outside_song
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "caret 0 3 0")
set_tests_properties(cli.edit_rejects_caret_outside_song PROPERTIES
  PASS_REGULAR_EXPRESSION "the song has no such caret position")

add_test(NAME cli.edit_rejects_fret_without_track COMMAND elara-cli edit "fret 3")
set_tests_properties(cli.edit_rejects_fret_without_track PROPERTIES
  PASS_REGULAR_EXPRESSION "clampCaret: a song without tracks or measures has no caret")

add_test(NAME cli.edit_rejects_unknown_step COMMAND elara-cli edit "explode 2")
set_tests_properties(cli.edit_rejects_unknown_step PROPERTIES
  PASS_REGULAR_EXPRESSION "unknown step: explode")

add_test(NAME cli.edit_rejects_undo_without_history COMMAND elara-cli edit undo)
set_tests_properties(cli.edit_rejects_undo_without_history PROPERTIES
  PASS_REGULAR_EXPRESSION "Document: nothing to undo")

# Transposition (ADR-0026): the open high E down a semitone is D#4 on the B
# string, and the keys follow to B major.
set(ELARA_CLI_TRANSPOSED "${CMAKE_CURRENT_BINARY_DIR}/cli-transposed.elara")
add_test(NAME cli.edit_transpose
  COMMAND elara-cli --json edit --out "${ELARA_CLI_TRANSPOSED}" "add-track electric-guitar"
    "add-track flute" "add-track drum-kit" "append-measures 2" "note 0 0 1 0 1" "transpose -1")
set_tests_properties(cli.edit_transpose PROPERTIES
  FIXTURES_SETUP cli_transposed
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{\"time\":\"4/4\",\"key\":\"B major\"},{\"time\":\"4/4\",\"key\":\"B major\"}\\].*\"undo\":{\"count\":6,\"next\":\"Transpose\"}")
add_test(NAME cli.dump_transposed COMMAND elara-cli --json dump "${ELARA_CLI_TRANSPOSED}")
set_tests_properties(cli.dump_transposed PROPERTIES
  FIXTURES_REQUIRED cli_transposed
  PASS_REGULAR_EXPRESSION "\"notes\":\\[{\"pitch\":\"D#4\",\"string\":2,\"fret\":4}\\]")
add_test(NAME cli.edit_transpose_measures_and_tracks
  COMMAND elara-cli --json edit "add-track electric-guitar" "add-track flute" "append-measures 3"
    "transpose +2 measures 1 1 tracks 0")
set_tests_properties(cli.edit_transpose_measures_and_tracks PROPERTIES
  PASS_REGULAR_EXPRESSION "\"key\":\"C major\"},{\"time\":\"4/4\",\"key\":\"C major\"},{\"time\":\"4/4\",\"key\":\"C major\"}\\].*\"undo\":{\"count\":4,\"next\":\"Transpose\"}")
add_test(NAME cli.edit_rejects_unplayable_transpose
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "note 0 0 6 0 1" "transpose -1")
set_tests_properties(cli.edit_rejects_unplayable_transpose PROPERTIES
  PASS_REGULAR_EXPRESSION "measure 1: no free string can play D#2")
# Retuning (ADR-0046): A2 at the fifth fret of the low string moves to the
# seventh in drop D; with a capo and the frets kept, G2 at the third fret
# sounds A2.
set(ELARA_CLI_RETUNED "${CMAKE_CURRENT_BINARY_DIR}/cli-retuned.elara")
add_test(NAME cli.edit_tuning
  COMMAND elara-cli --json edit --out "${ELARA_CLI_RETUNED}" "add-track electric-guitar"
    "append-measures 1" "note 0 0 6 5 1" "tuning 0 guitar-drop-d")
set_tests_properties(cli.edit_tuning PROPERTIES
  FIXTURES_SETUP cli_retuned
  PASS_REGULAR_EXPRESSION "\"tuning\":\"D2 A2 D3 G3 B3 E4\",\"capo\":0,.*\"undo\":{\"count\":4,\"next\":\"Change tuning\"}")
add_test(NAME cli.dump_retuned COMMAND elara-cli --json dump "${ELARA_CLI_RETUNED}")
set_tests_properties(cli.dump_retuned PROPERTIES
  FIXTURES_REQUIRED cli_retuned
  PASS_REGULAR_EXPRESSION "\"notes\":\\[{\"pitch\":\"A2\",\"string\":6,\"fret\":7}\\]")
set(ELARA_CLI_CAPO "${CMAKE_CURRENT_BINARY_DIR}/cli-capo.elara")
add_test(NAME cli.edit_capo_keeping_frets
  COMMAND elara-cli --json edit --out "${ELARA_CLI_CAPO}" "add-track electric-guitar"
    "append-measures 1" "note 0 0 6 3 1" "tuning 0 capo 2 frets")
set_tests_properties(cli.edit_capo_keeping_frets PROPERTIES
  FIXTURES_SETUP cli_capo
  PASS_REGULAR_EXPRESSION "\"tuning\":\"E2 A2 D3 G3 B3 E4\",\"capo\":2,")
add_test(NAME cli.dump_capo COMMAND elara-cli --json dump "${ELARA_CLI_CAPO}")
set_tests_properties(cli.dump_capo PROPERTIES
  FIXTURES_REQUIRED cli_capo
  PASS_REGULAR_EXPRESSION "\"notes\":\\[{\"pitch\":\"A2\",\"string\":6,\"fret\":3}\\]")
add_test(NAME cli.edit_rejects_unknown_tuning
  COMMAND elara-cli edit "add-track electric-guitar" "tuning 0 guitar-banjo-x")
set_tests_properties(cli.edit_rejects_unknown_tuning PROPERTIES
  PASS_REGULAR_EXPRESSION "not a tuning: guitar-banjo-x")
add_test(NAME cli.edit_rejects_unplayable_tuning
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "note 0 0 6 0 1"
    "tuning 0 capo 2")
set_tests_properties(cli.edit_rejects_unplayable_tuning PROPERTIES
  PASS_REGULAR_EXPRESSION "measure 1: no free string can play E2")
# Tuning changes (ADR-0201): A2 at the fifth fret of the low string in both
# measures; from the second the string drops to D, where A2 moves to the
# seventh fret and a new open string plays D2. Saved, read back, and taken
# away again.
set(ELARA_CLI_TUNING_CHANGE "${CMAKE_CURRENT_BINARY_DIR}/cli-tuning-change.elara")
add_test(NAME cli.edit_tuning_change
  COMMAND elara-cli --json edit --out "${ELARA_CLI_TUNING_CHANGE}" "add-track electric-guitar"
    "append-measures 2" "note 0 0 6 5 1" "note 0 1 6 5 2" "tuning 0 guitar-drop-d from 1"
    "note 0 1 6 0 2")
set_tests_properties(cli.edit_tuning_change PROPERTIES
  FIXTURES_SETUP cli_tuning_change
  PASS_REGULAR_EXPRESSION "\"tuning\":\"E2 A2 D3 G3 B3 E4\",\"capo\":0,\"tuningChanges\":\\[{\"measure\":1,\"tuning\":\"D2 A2 D3 G3 B3 E4\"}\\],.*\"issues\":\\[\\].*\"undo\":{\"count\":6,")
add_test(NAME cli.dump_tuning_change COMMAND elara-cli --json dump "${ELARA_CLI_TUNING_CHANGE}")
set_tests_properties(cli.dump_tuning_change PROPERTIES
  FIXTURES_REQUIRED cli_tuning_change
  PASS_REGULAR_EXPRESSION "\"tunings\":\\[{\"measure\":1,\"tuning\":\"D2 A2 D3 G3 B3 E4\"}\\].*\"notes\":\\[{\"pitch\":\"A2\",\"string\":6,\"fret\":5}\\].*\"notes\":\\[{\"pitch\":\"A2\",\"string\":6,\"fret\":7}\\].*\"notes\":\\[{\"pitch\":\"D2\",\"string\":6,\"fret\":0}\\]")
add_test(NAME cli.dump_tuning_change_text COMMAND elara-cli dump "${ELARA_CLI_TUNING_CHANGE}")
set_tests_properties(cli.dump_tuning_change_text PROPERTIES
  FIXTURES_REQUIRED cli_tuning_change
  PASS_REGULAR_EXPRESSION "tuning E2 A2 D3 G3 B3 E4, D2 A2 D3 G3 B3 E4 from measure 1")
# Drawn where it starts: the sixth string's number in a circle and its new note.
add_test(NAME cli.render_tuning_change
  COMMAND elara-cli --json render "${ELARA_CLI_TUNING_CHANGE}" --view both)
set_tests_properties(cli.render_tuning_change PROPERTIES
  FIXTURES_REQUIRED cli_tuning_change
  PASS_REGULAR_EXPRESSION "\"parenthesis\":0,\"tuning\":6,\"sound\":0\}.*{\"text\":\"6\",\"role\":\"tuning\",\"measure\":1,.*{\"text\":\"= D\",\"role\":\"tuning\",\"measure\":1,")
add_test(NAME cli.edit_tuning_change_back
  COMMAND elara-cli --json edit --in "${ELARA_CLI_TUNING_CHANGE}" "tuning 0 none from 1 frets")
set_tests_properties(cli.edit_tuning_change_back PROPERTIES
  FIXTURES_REQUIRED cli_tuning_change
  PASS_REGULAR_EXPRESSION "\"tuningChanges\":\\[\\],.*\"issues\":\\[\\].*\"next\":\"Change tuning\"")
add_test(NAME cli.edit_rejects_tuning_change_strings
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "tuning 0 bass from 1")
set_tests_properties(cli.edit_rejects_tuning_change_strings PROPERTIES
  PASS_REGULAR_EXPRESSION "the staff has 6 strings, the tuning 4")
add_test(NAME cli.edit_rejects_tuning_change_capo
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "tuning 0 guitar capo 2 from 1")
set_tests_properties(cli.edit_rejects_tuning_change_capo PROPERTIES
  PASS_REGULAR_EXPRESSION "a tuning change keeps the capo")
# Signs and jumps (ADR-0049): 0 | 1 segno | 2 to coda | 3 D.S. al Coda | 4 coda | 5,
# saved, read back and played in order.
set(ELARA_CLI_JUMPS "${CMAKE_CURRENT_BINARY_DIR}/cli-jumps.elara")
add_test(NAME cli.edit_jumps
  COMMAND elara-cli --json edit --out "${ELARA_CLI_JUMPS}" "add-track electric-guitar"
    "append-measures 6" "sign 1 segno" "sign 2 to-coda" "jump 3 dal-segno al-coda" "sign 4 coda")
set_tests_properties(cli.edit_jumps PROPERTIES
  FIXTURES_SETUP cli_jumps
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{\"time\":\"4/4\",\"key\":\"C major\"},{[^}]*\"signs\":\\[\"segno\"\\]},{[^}]*\"signs\":\\[\"to-coda\"\\]},{[^}]*\"jump\":\"dal-segno\",\"jumpThen\":\"al-coda\"},{[^}]*\"signs\":\\[\"coda\"\\]},.*\"undo\":{\"count\":6,\"next\":\"Change navigation marks\"}")
add_test(NAME cli.dump_jumps COMMAND elara-cli --json dump "${ELARA_CLI_JUMPS}")
set_tests_properties(cli.dump_jumps PROPERTIES
  FIXTURES_REQUIRED cli_jumps
  PASS_REGULAR_EXPRESSION "\"jump\":\"dal-segno\",\"jumpThen\":\"al-coda\"")
add_test(NAME cli.sequence_jumps COMMAND elara-cli sequence "${ELARA_CLI_JUMPS}")
set_tests_properties(cli.sequence_jumps PROPERTIES
  FIXTURES_REQUIRED cli_jumps
  PASS_REGULAR_EXPRESSION "played measures: 1 2 3 4 2 3 5 6\n")
add_test(NAME cli.edit_clears_jumps
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 2"
    "sign 0 segno fine" "jump 1 da-capo" "sign 0 none" "jump 1 none")
set_tests_properties(cli.edit_clears_jumps PROPERTIES
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{\"time\":\"4/4\",\"key\":\"C major\"},{\"time\":\"4/4\",\"key\":\"C major\"}\\],.*\"undo\":{\"count\":6,")
add_test(NAME cli.edit_rejects_unknown_sign
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "sign 0 dolce")
add_test(NAME cli.edit_rejects_unknown_jump
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "jump 0 da-capo al-segno")
set_tests_properties(cli.edit_rejects_unknown_sign PROPERTIES
  PASS_REGULAR_EXPRESSION "not a sign: dolce")
set_tests_properties(cli.edit_rejects_unknown_jump PROPERTIES
  PASS_REGULAR_EXPRESSION "jump: not al-fine, al-coda or al-double-coda: al-segno")
# Tempo changes (ADR-0042): 0 at the song's 120 | 1 from 60 | 2 from 240. Each
# 4/4 measure of rests lasts 2 s, then 4 s, then 1 s.
set(ELARA_CLI_TEMPO "${CMAKE_CURRENT_BINARY_DIR}/cli-tempo.elara")
add_test(NAME cli.edit_tempo
  COMMAND elara-cli --json edit --out "${ELARA_CLI_TEMPO}" "add-track electric-guitar"
    "append-measures 3" "tempo-from 1 60" "tempo-from 2 240")
set_tests_properties(cli.edit_tempo PROPERTIES
  FIXTURES_SETUP cli_tempo
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{\"time\":\"4/4\",\"key\":\"C major\"},{[^}]*\"tempo\":60},{[^}]*\"tempo\":240}\\],.*\"undo\":{\"count\":4,\"next\":\"Change tempo\"}")
add_test(NAME cli.sequence_tempo COMMAND elara-cli sequence "${ELARA_CLI_TEMPO}")
set_tests_properties(cli.sequence_tempo PROPERTIES
  FIXTURES_REQUIRED cli_tempo
  PASS_REGULAR_EXPRESSION "3 measures, 0 notes, [0-9]+ events in 7\\.000 s")
# Drawn above the first staff: a mark (a note and its number) at the start and
# one at each change, in measures 1 and 2.
add_test(NAME cli.render_tempo COMMAND elara-cli --json render "${ELARA_CLI_TEMPO}")
set_tests_properties(cli.render_tempo PROPERTIES
  FIXTURES_REQUIRED cli_tempo
  PASS_REGULAR_EXPRESSION "\"tempo\":6,")
# Gradual tempo changes (ADR-0082): measure 1 speeds up from 60 to measure 2's
# 120, so it lasts 4 ln 2 s instead of 4 (2 s + 2.773 s + 2 s); drawn as the
# marks of tempo-from with "accel." and a dashed line after the second.
set(ELARA_CLI_GRADUAL "${CMAKE_CURRENT_BINARY_DIR}/cli-gradual.elara")
add_test(NAME cli.edit_gradual_tempo
  COMMAND elara-cli --json edit --out "${ELARA_CLI_GRADUAL}" "add-track electric-guitar"
    "append-measures 4" "tempo-from 1 60" "tempo-gradual 1 on" "tempo-from 3 120")
set_tests_properties(cli.edit_gradual_tempo PROPERTIES
  FIXTURES_SETUP cli_gradual
  PASS_REGULAR_EXPRESSION "{[^}]*\"tempo\":60,\"gradual\":true},{[^}]*},{[^}]*\"tempo\":120}\\],.*\"undo\":{\"count\":5,\"next\":\"Change tempo\"}")
add_test(NAME cli.sequence_gradual_tempo COMMAND elara-cli sequence "${ELARA_CLI_GRADUAL}")
set_tests_properties(cli.sequence_gradual_tempo PROPERTIES
  FIXTURES_REQUIRED cli_gradual
  PASS_REGULAR_EXPRESSION "4 measures, 0 notes, [0-9]+ events in 9\\.545 s")
add_test(NAME cli.render_gradual_tempo COMMAND elara-cli --json render "${ELARA_CLI_GRADUAL}")
set_tests_properties(cli.render_gradual_tempo PROPERTIES
  FIXTURES_REQUIRED cli_gradual
  PASS_REGULAR_EXPRESSION "\"tempo\":8,")
# Each text says its face (ADR-0133): the tempo in bold, "accel." in italics.
add_test(NAME cli.render_text_faces COMMAND elara-cli --json render "${ELARA_CLI_GRADUAL}")
set_tests_properties(cli.render_text_faces PROPERTIES
  FIXTURES_REQUIRED cli_gradual
  PASS_REGULAR_EXPRESSION "{\"text\":\"= 60\",\"role\":\"tempo\",[^}]*\"face\":\"bold\",[^}]*},{\"text\":\"accel\\.\",\"role\":\"tempo\",[^}]*\"face\":\"italic\",")
add_test(NAME cli.edit_rejects_gradual_word
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "tempo-gradual 1 maybe")
set_tests_properties(cli.edit_rejects_gradual_word PROPERTIES
  PASS_REGULAR_EXPRESSION "tempo-gradual: on or off, not maybe")
add_test(NAME cli.edit_clears_tempo
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 2" "tempo-from 1 60"
    "tempo-from 1 none")
set_tests_properties(cli.edit_clears_tempo PROPERTIES
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{\"time\":\"4/4\",\"key\":\"C major\"},{\"time\":\"4/4\",\"key\":\"C major\"}\\],.*\"undo\":{\"count\":4,")
add_test(NAME cli.edit_rejects_tempo_out_of_range
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "tempo-from 1 5")
# The first measure's tempo is the song's, in the beat it counts in (ADR-0042),
# as the app's measure popup sets it.
add_test(NAME cli.edit_tempo_from_first_measure
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 2" "tempo-from 0 90"
    "tempo-from 0 none")
set_tests_properties(cli.edit_rejects_tempo_out_of_range PROPERTIES
  PASS_REGULAR_EXPRESSION "tempo-from: 10 to 999 beats per minute, not 5")
set_tests_properties(cli.edit_tempo_from_first_measure PROPERTIES
  PASS_REGULAR_EXPRESSION "{\"title\":\"\",\"tempo\":90,.*\"undo\":{\"count\":3,\"next\":\"Change tempo\"}")
# Triplet feel (ADR-0104): swung eighths from measure 1, straight again in
# measure 2; at quarter = 120 the second eighth starts after a third of a
# second, saved, read back and played.
set(ELARA_CLI_FEEL "${CMAKE_CURRENT_BINARY_DIR}/cli-feel.elara")
add_test(NAME cli.edit_sets_triplet_feel
  COMMAND elara-cli --json edit --out "${ELARA_CLI_FEEL}" "add-track electric-guitar"
    "append-measures 2" "note 0 0 1 3 8" "note 0 0 1 5 8" "feel 0 eighth" "feel 1 none")
set_tests_properties(cli.edit_sets_triplet_feel PROPERTIES
  FIXTURES_SETUP cli_feel
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{\"time\":\"4/4\",\"key\":\"C major\",\"tripletFeel\":\"eighth\"},{\"time\":\"4/4\",\"key\":\"C major\"}\\],.*\"undo\":{\"count\":6,\"next\":\"Change triplet feel\"}")
add_test(NAME cli.sequence_triplet_feel COMMAND elara-cli sequence "${ELARA_CLI_FEEL}" --events)
set_tests_properties(cli.sequence_triplet_feel PROPERTIES
  FIXTURES_REQUIRED cli_feel
  PASS_REGULAR_EXPRESSION " +0\\.000 on   track 0  key  [0-9]+ velocity +[0-9]+\n +0\\.333 off  track 0  key  [0-9]+ velocity   0\n +0\\.333 on   track 0  key ")
add_test(NAME cli.edit_rejects_unknown_triplet_feel
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "feel 0 shuffle")
set_tests_properties(cli.edit_rejects_unknown_triplet_feel PROPERTIES
  PASS_REGULAR_EXPRESSION "not a triplet feel: shuffle")
# Repeats and alternate endings (ADR-0016): |: 1 | 2 (1., 2.) :| 3 (3.) | 4, played
# three times through, saved, read back and played in order.
set(ELARA_CLI_REPEATS "${CMAKE_CURRENT_BINARY_DIR}/cli-repeats.elara")
add_test(NAME cli.edit_repeats
  COMMAND elara-cli --json edit --out "${ELARA_CLI_REPEATS}" "add-track electric-guitar"
    "append-measures 4" "repeat 0 start" "repeat 1 end 3" "ending 1 1 2" "ending 2 3")
set_tests_properties(cli.edit_repeats PROPERTIES
  FIXTURES_SETUP cli_repeats
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{[^}]*\"repeatStart\":true},{[^}]*\"repeatTimes\":3,\"endings\":\\[1,2\\]},{[^}]*\"endings\":\\[3\\]},{\"time\":\"4/4\",\"key\":\"C major\"}\\],.*\"undo\":{\"count\":6,\"next\":\"Change repeats\"}")
add_test(NAME cli.dump_repeats COMMAND elara-cli --json dump "${ELARA_CLI_REPEATS}")
set_tests_properties(cli.dump_repeats PROPERTIES
  FIXTURES_REQUIRED cli_repeats
  PASS_REGULAR_EXPRESSION "\"repeatTimes\":3,\"alternateEndings\":\\[1,2\\]")
add_test(NAME cli.sequence_edited_repeats COMMAND elara-cli sequence "${ELARA_CLI_REPEATS}")
set_tests_properties(cli.sequence_edited_repeats PROPERTIES
  FIXTURES_REQUIRED cli_repeats
  PASS_REGULAR_EXPRESSION "played measures: 1 2 1 2 1 3 4\n")
add_test(NAME cli.edit_clears_repeats
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 1"
    "repeat 0 start end 2" "ending 0 1" "repeat 0 none" "ending 0 none")
set_tests_properties(cli.edit_clears_repeats PROPERTIES
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{\"time\":\"4/4\",\"key\":\"C major\"}\\],.*\"undo\":{\"count\":6,")
add_test(NAME cli.edit_rejects_single_repeat
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "repeat 0 end 1")
add_test(NAME cli.edit_rejects_unknown_repeat
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "repeat 0 twice")
add_test(NAME cli.edit_rejects_ending_past_eight
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "ending 0 9")
add_test(NAME cli.edit_rejects_ending_zero
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "ending 0 0")
set_tests_properties(cli.edit_rejects_single_repeat PROPERTIES
  PASS_REGULAR_EXPRESSION "repeat: a section plays 2 to 255 times, not 1")
set_tests_properties(cli.edit_rejects_unknown_repeat PROPERTIES
  PASS_REGULAR_EXPRESSION "not a repeat: twice")
set_tests_properties(cli.edit_rejects_ending_past_eight PROPERTIES
  PASS_REGULAR_EXPRESSION "ending: times through are 1 to 8, not 9")
set_tests_properties(cli.edit_rejects_ending_zero PROPERTIES
  PASS_REGULAR_EXPRESSION "ending: times through are 1 to 8, not 0")
# Double barlines (ADR-0103): two set and one taken off again, each one undo
# step, saved and read back.
set(ELARA_CLI_DOUBLE_BARS "${CMAKE_CURRENT_BINARY_DIR}/cli-double-bars.elara")
add_test(NAME cli.edit_sets_double_barlines
  COMMAND elara-cli --json edit --out "${ELARA_CLI_DOUBLE_BARS}" "add-track electric-guitar"
    "append-measures 3" "barline 1 double" "barline 2 double" "barline 2 single")
set_tests_properties(cli.edit_sets_double_barlines PROPERTIES
  FIXTURES_SETUP cli_double_bars
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{\"time\":\"4/4\",\"key\":\"C major\"},{\"time\":\"4/4\",\"key\":\"C major\",\"doubleBar\":true},{\"time\":\"4/4\",\"key\":\"C major\"}\\],.*\"undo\":{\"count\":5,\"next\":\"Change barline\"}")
add_test(NAME cli.dump_double_barlines COMMAND elara-cli --json dump "${ELARA_CLI_DOUBLE_BARS}")
set_tests_properties(cli.dump_double_barlines PROPERTIES
  FIXTURES_REQUIRED cli_double_bars
  PASS_REGULAR_EXPRESSION "\"doubleBar\":true")
add_test(NAME cli.edit_rejects_unknown_barline
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "barline 0 triple")
set_tests_properties(cli.edit_rejects_unknown_barline PROPERTIES
  PASS_REGULAR_EXPRESSION "barline: expected double or single, not triple")
# Copy and paste (ADR-0027): a measure pasted over the next, and a 3/4 measure
# pasted into a new measure before the first, bringing its time signature.
add_test(NAME cli.edit_copy_paste
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 2" "note 0 0 6 3 1"
    "copy 0 1" "paste 1")
set_tests_properties(cli.edit_copy_paste PROPERTIES
  PASS_REGULAR_EXPRESSION "\"beats\":2,\"notes\":2}\\],\"measureCount\":2,.*\"undo\":{\"count\":4,\"next\":\"Paste\"}")
add_test(NAME cli.edit_paste_insert
  COMMAND elara-cli --json edit "add-track electric-guitar" "add-track flute" "append-measures 2"
    "time 1 3/4" "note 0 1 6 3 2." "copy 1 1 track 0" "paste 0 insert")
set_tests_properties(cli.edit_paste_insert PROPERTIES
  PASS_REGULAR_EXPRESSION "\"name\":\"Electric Guitar\",.*\"beats\":2,\"notes\":2}.*\"measureCount\":3,\"measures\":\\[{\"time\":\"3/4\",\"key\":\"C major\"},{\"time\":\"4/4\",\"key\":\"C major\"},{\"time\":\"3/4\",\"key\":\"C major\"}\\]")
add_test(NAME cli.edit_rejects_paste_without_copy
  COMMAND elara-cli edit "add-track flute" "append-measures 1" "paste 0")
set_tests_properties(cli.edit_rejects_paste_without_copy PROPERTIES
  PASS_REGULAR_EXPRESSION "Paste: nothing to paste")
add_test(NAME cli.edit_rejects_malformed_copy
  COMMAND elara-cli edit "add-track flute" "append-measures 1" "copy 0 1 tracks 0")
set_tests_properties(cli.edit_rejects_malformed_copy PROPERTIES
  PASS_REGULAR_EXPRESSION "copy: expected track or from: tracks")
# Measures copied from another song open beside it (ADR-0160): a guitar riff
# in 3/4 saved here, pasted into new measures of a new song's second track,
# bringing its time signature.
set(ELARA_CLI_RIFF "${CMAKE_CURRENT_BINARY_DIR}/cli-riff.elara")
add_test(NAME cli.edit_saves_a_riff
  COMMAND elara-cli --json edit --out "${ELARA_CLI_RIFF}" "add-track electric-guitar"
    "append-measures 2" "time 0 3/4" "note 0 0 6 3 2." "note 0 1 5 2 2.")
set_tests_properties(cli.edit_saves_a_riff PROPERTIES
  FIXTURES_SETUP cli_riff
  PASS_REGULAR_EXPRESSION "\"beats\":2,\"notes\":2}\\],\"measureCount\":2")
add_test(NAME cli.edit_copies_from_another_song
  COMMAND elara-cli --json edit --from "${ELARA_CLI_RIFF}" "add-track flute"
    "add-track electric-guitar" "append-measures 1" "copy 0 2 track 0 from 1"
    "paste 0 track 1 insert")
set_tests_properties(cli.edit_copies_from_another_song PROPERTIES
  FIXTURES_REQUIRED cli_riff
  PASS_REGULAR_EXPRESSION "\"beats\":0,\"notes\":0},{\"name\":\"Electric Guitar\",.*\"beats\":2,\"notes\":2}\\],\"measureCount\":3,\"measures\":\\[{\"time\":\"3/4\",\"key\":\"C major\"},{\"time\":\"3/4\",\"key\":\"C major\"},{\"time\":\"4/4\",\"key\":\"C major\"}\\]")
add_test(NAME cli.edit_rejects_copy_from_a_song_not_open
  COMMAND elara-cli edit --from "${ELARA_CLI_RIFF}" "add-track flute" "append-measures 1"
    "copy 0 1 from 2")
set_tests_properties(cli.edit_rejects_copy_from_a_song_not_open PROPERTIES
  FIXTURES_REQUIRED cli_riff
  PASS_REGULAR_EXPRESSION "copy: no song 2 open beside it \\(1 with --from\\)")
add_test(NAME cli.edit_rejects_a_song_beside_it_that_does_not_open
  COMMAND elara-cli edit --from "${CMAKE_CURRENT_BINARY_DIR}/no-such-riff.elara" "add-track flute")
set_tests_properties(cli.edit_rejects_a_song_beside_it_that_does_not_open PROPERTIES
  PASS_REGULAR_EXPRESSION "no-such-riff.elara: ")
add_test(NAME cli.edit_rejects_malformed_transpose
  COMMAND elara-cli edit "add-track flute" "append-measures 1" "transpose 2 bars 1")
set_tests_properties(cli.edit_rejects_malformed_transpose PROPERTIES
  PASS_REGULAR_EXPRESSION "transpose: expected measures or tracks: bars")

# Song files: create, edit, dump (ADR-0006). The cases share files through fixtures.
set(ELARA_CLI_SONG "${CMAKE_CURRENT_BINARY_DIR}/cli-song.elara")
set(ELARA_CLI_EDITED "${CMAKE_CURRENT_BINARY_DIR}/cli-edited.elara")

add_test(NAME cli.new_creates_song
  COMMAND elara-cli --json new "${ELARA_CLI_SONG}" --force --title Etude
    --track electric-guitar --track electric-bass --measures 8 --time 6/8 --key "D major" --tempo 90)
set_tests_properties(cli.new_creates_song PROPERTIES
  FIXTURES_SETUP cli_song
  PASS_REGULAR_EXPRESSION "\"title\":\"Etude\",\"tracks\":2,\"measures\":8}")

add_test(NAME cli.dump_reads_song COMMAND elara-cli --json dump "${ELARA_CLI_SONG}")
set_tests_properties(cli.dump_reads_song PROPERTIES
  FIXTURES_REQUIRED cli_song
  PASS_REGULAR_EXPRESSION "\"info\":{\"title\":\"Etude\"},\"tempo\":{\"bpm\":90},\"measures\":\\[{\"timeSignature\":\"6/8\",\"keySignature\":\"D major\"}.*\"durationSeconds\":16,\"issues\":\\[\\]}")

add_test(NAME cli.new_refuses_to_overwrite COMMAND elara-cli new "${ELARA_CLI_SONG}")
set_tests_properties(cli.new_refuses_to_overwrite PROPERTIES
  FIXTURES_REQUIRED cli_song
  WILL_FAIL TRUE)

add_test(NAME cli.edit_file_and_save
  COMMAND elara-cli --json edit --in "${ELARA_CLI_SONG}" --out "${ELARA_CLI_EDITED}"
    "note 0 0 6 3 4." "fill 0 0" undo redo)
set_tests_properties(cli.edit_file_and_save PROPERTIES
  FIXTURES_REQUIRED cli_song
  FIXTURES_SETUP cli_edited
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":2,\"next\":\"Edit measure\"},\"redo\":{\"count\":0,\"next\":null},\"historyBytes\":[0-9]+,\"modified\":false}")

add_test(NAME cli.dump_reads_edited_song COMMAND elara-cli --json dump "${ELARA_CLI_EDITED}")
set_tests_properties(cli.dump_reads_edited_song PROPERTIES
  FIXTURES_REQUIRED cli_edited
  PASS_REGULAR_EXPRESSION "\"measures\":\\[\\[\\[{\"duration\":\"4\\.\",\"notes\":\\[{\"pitch\":\"G2\",\"string\":6,\"fret\":3}\\]},{\"duration\":\"4\\.\"}\\]\\]\\]")

add_test(NAME cli.dump_rejects_missing_file
  COMMAND elara-cli dump "${CMAKE_CURRENT_BINARY_DIR}/no-such-song.elara")
set_tests_properties(cli.dump_rejects_missing_file PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.dump_rejects_other_files
  COMMAND elara-cli dump "${CMAKE_CURRENT_SOURCE_DIR}/CMakeLists.txt")
set_tests_properties(cli.dump_rejects_other_files PROPERTIES WILL_FAIL TRUE)

# Import (ADR-0007) from the self-made corpus.
set(ELARA_CORPUS "${CMAKE_CURRENT_SOURCE_DIR}/../corpus")
set(ELARA_CLI_IMPORTED "${CMAKE_CURRENT_BINARY_DIR}/cli-imported.elara")

add_test(NAME cli.import_musicxml
  COMMAND elara-cli --json import "${ELARA_CORPUS}/musicxml/melody.musicxml")
set_tests_properties(cli.import_musicxml PROPERTIES
  PASS_REGULAR_EXPRESSION "\"format\":\"musicxml\",\"out\":null,\"warnings\":\\[\\],\"song\":{.*\"title\":\"Corpus Melody\".*\"issues\":\\[\\]}")

# Chord symbols under held notes split them into tied notes (ADR-0096): the
# whole E under C and Am becomes two tied halves.
add_test(NAME cli.import_splits_held_notes_under_chords
  COMMAND elara-cli --json import "${ELARA_CORPUS}/musicxml/lead-sheet.musicxml")
set_tests_properties(cli.import_splits_held_notes_under_chords PROPERTIES
  PASS_REGULAR_EXPRESSION "{\"duration\":\"2\",\"chord\":{\"name\":\"C\"},\"notes\":\\[{\"pitch\":\"E5\"}\\]},{\"duration\":\"2\",\"chord\":{\"name\":\"Am\"},\"notes\":\\[{\"pitch\":\"E5\",\"effects\":{\"tiedFromPrevious\":true}}")
add_test(NAME cli.import_musicxml_reports_warnings
  COMMAND elara-cli --json import "${ELARA_CORPUS}/musicxml/transposing.musicxml")
set_tests_properties(cli.import_musicxml_reports_warnings PROPERTIES
  PASS_REGULAR_EXPRESSION "\"warnings\":\\[[^]]*\"pickup measure filled with leading rests \\(measure 1\\)\"")

add_test(NAME cli.import_musicxml_saves_native
  COMMAND elara-cli import "${ELARA_CORPUS}/musicxml/guitar-tab.musicxml"
    --out "${ELARA_CLI_IMPORTED}" --force)
set_tests_properties(cli.import_musicxml_saves_native PROPERTIES FIXTURES_SETUP cli_imported)

add_test(NAME cli.dump_reads_imported_song COMMAND elara-cli --json dump "${ELARA_CLI_IMPORTED}")
set_tests_properties(cli.dump_reads_imported_song PROPERTIES
  FIXTURES_REQUIRED cli_imported
  PASS_REGULAR_EXPRESSION "\"clef\":\"treble-8vb\",\"tuning\":\"D2 A2 D3 G3 B3 E4\",\"capo\":2")

add_test(NAME cli.import_rejects_unknown_types
  COMMAND elara-cli import "${CMAKE_CURRENT_SOURCE_DIR}/CMakeLists.txt")
set_tests_properties(cli.import_rejects_unknown_types PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.import_rejects_missing_file
  COMMAND elara-cli import "${CMAKE_CURRENT_BINARY_DIR}/no-such-score.musicxml")
set_tests_properties(cli.import_rejects_missing_file PROPERTIES WILL_FAIL TRUE)

# Export (ADR-0007): the imported guitar song goes back to MusicXML and in again.
set(ELARA_CLI_EXPORTED "${CMAKE_CURRENT_BINARY_DIR}/cli-exported.musicxml")

add_test(NAME cli.export_musicxml
  COMMAND elara-cli --json export "${ELARA_CLI_IMPORTED}" "${ELARA_CLI_EXPORTED}" --force)
set_tests_properties(cli.export_musicxml PROPERTIES
  FIXTURES_REQUIRED cli_imported
  FIXTURES_SETUP cli_exported
  PASS_REGULAR_EXPRESSION "\"format\":\"musicxml\",\"compressed\":false,\"bytes\":[1-9][0-9]*,\"warnings\":\\[\\]}")

add_test(NAME cli.import_reads_exported_musicxml
  COMMAND elara-cli --json import "${ELARA_CLI_EXPORTED}")
set_tests_properties(cli.import_reads_exported_musicxml PROPERTIES
  FIXTURES_REQUIRED cli_exported
  PASS_REGULAR_EXPRESSION "\"warnings\":\\[\\],.*\"clef\":\"treble-8vb\",\"tuning\":\"D2 A2 D3 G3 B3 E4\",\"capo\":2")

add_test(NAME cli.export_mxl
  COMMAND elara-cli --json export "${ELARA_CLI_IMPORTED}"
    "${CMAKE_CURRENT_BINARY_DIR}/cli-exported.mxl" --force)
set_tests_properties(cli.export_mxl PROPERTIES
  FIXTURES_REQUIRED cli_imported
  PASS_REGULAR_EXPRESSION "\"compressed\":true")

add_test(NAME cli.export_refuses_to_replace
  COMMAND elara-cli export "${ELARA_CLI_IMPORTED}" "${ELARA_CLI_EXPORTED}")
set_tests_properties(cli.export_refuses_to_replace PROPERTIES
  FIXTURES_REQUIRED cli_exported
  WILL_FAIL TRUE)

add_test(NAME cli.export_rejects_unknown_types
  COMMAND elara-cli export "${ELARA_CLI_IMPORTED}" "${CMAKE_CURRENT_BINARY_DIR}/song.txt")
set_tests_properties(cli.export_rejects_unknown_types PROPERTIES
  FIXTURES_REQUIRED cli_imported
  WILL_FAIL TRUE)

# MIDI (ADR-0009): the imported guitar song goes out as MIDI and in again.
set(ELARA_CLI_MIDI "${CMAKE_CURRENT_BINARY_DIR}/cli-exported.mid")

add_test(NAME cli.export_midi
  COMMAND elara-cli --json export "${ELARA_CLI_IMPORTED}" "${ELARA_CLI_MIDI}" --force)
set_tests_properties(cli.export_midi PROPERTIES
  FIXTURES_REQUIRED cli_imported
  FIXTURES_SETUP cli_midi
  PASS_REGULAR_EXPRESSION "\"format\":\"midi\",\"compressed\":false")

add_test(NAME cli.import_reads_exported_midi
  COMMAND elara-cli --json import "${ELARA_CLI_MIDI}")
set_tests_properties(cli.import_reads_exported_midi PROPERTIES
  FIXTURES_REQUIRED cli_midi
  PASS_REGULAR_EXPRESSION "\"format\":\"midi\".*\"issues\":\\[\\]")

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/damaged.mid" "MThd, but not a MIDI file")
add_test(NAME cli.import_rejects_damaged_midi
  COMMAND elara-cli import "${CMAKE_CURRENT_BINARY_DIR}/damaged.mid")
set_tests_properties(cli.import_rejects_damaged_midi PROPERTIES WILL_FAIL TRUE)

# Karaoke files (ADR-0084): read for their words, title and artist.
add_test(NAME cli.import_karaoke
  COMMAND elara-cli --json import "${ELARA_CORPUS}/midi/karaoke.kar")
set_tests_properties(cli.import_karaoke PROPERTIES
  PASS_REGULAR_EXPRESSION "\"title\":\"Corpus Song\",\"artist\":\"Ghost in the Groove\".*\"lyrics\":\\[\"Hel-\"\\]")
add_test(NAME cli.export_rejects_karaoke
  COMMAND elara-cli export "${ELARA_CLI_IMPORTED}" "${CMAKE_CURRENT_BINARY_DIR}/out.kar")
set_tests_properties(cli.export_rejects_karaoke PROPERTIES
  FIXTURES_REQUIRED cli_imported WILL_FAIL TRUE)

# Guitar Pro (ADR-0010): read only.
add_test(NAME cli.import_guitar_pro
  COMMAND elara-cli --json import "${ELARA_CORPUS}/gp/guitar-techniques.gp")
set_tests_properties(cli.import_guitar_pro PROPERTIES
  PASS_REGULAR_EXPRESSION "\"format\":\"guitarpro\".*\"title\":\"Corpus Guitar Techniques\".*\"capo\":2")

add_test(NAME cli.export_rejects_guitar_pro
  COMMAND elara-cli export "${ELARA_CLI_IMPORTED}" "${CMAKE_CURRENT_BINARY_DIR}/out.gp")
set_tests_properties(cli.export_rejects_guitar_pro PROPERTIES
  FIXTURES_REQUIRED cli_imported WILL_FAIL TRUE)

# Text tablature (ADR-0209): staves found among prose, every guess a warning.
add_test(NAME cli.import_text_tab
  COMMAND elara-cli --json import "${ELARA_CORPUS}/text/riff.txt")
set_tests_properties(cli.import_text_tab PROPERTIES
  PASS_REGULAR_EXPRESSION "\"format\":\"text\",\"out\":null,\"warnings\":\\[[^]]*\"no time signature written: 4/4 assumed\".*\"title\":\"Corpus Riff\"")
add_test(NAME cli.import_text_tab_text
  COMMAND elara-cli import "${ELARA_CORPUS}/text/rhythm-line.txt")
set_tests_properties(cli.import_text_tab_text PROPERTIES
  PASS_REGULAR_EXPRESSION "imported [^\n]*rhythm-line\\.txt \\(text tablature\\).*warning: Electric Guitar: rhythm guessed from the spacing \\(measure 3\\)")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/no-staff.txt" "Only words here.\n---------------\n")
add_test(NAME cli.import_text_tab_without_staff
  COMMAND elara-cli import "${CMAKE_CURRENT_BINARY_DIR}/no-staff.txt")
set_tests_properties(cli.import_text_tab_without_staff PROPERTIES
  PASS_REGULAR_EXPRESSION "no-staff\\.txt: no tablature found")
add_test(NAME cli.export_rejects_text_tab
  COMMAND elara-cli export "${ELARA_CLI_IMPORTED}" "${CMAKE_CURRENT_BINARY_DIR}/out.txt")
set_tests_properties(cli.export_rejects_text_tab PROPERTIES
  FIXTURES_REQUIRED cli_imported WILL_FAIL TRUE)

# Paths are UTF-8 on every platform (on Windows through the elara-cli manifest).
set(_unicode_score "${CMAKE_CURRENT_BINARY_DIR}/canción-曲.musicxml")
file(COPY_FILE "${ELARA_CORPUS}/musicxml/melody.musicxml" "${_unicode_score}" ONLY_IF_DIFFERENT)
add_test(NAME cli.import_unicode_path COMMAND elara-cli --json import "${_unicode_score}")
set_tests_properties(cli.import_unicode_path PROPERTIES
  PASS_REGULAR_EXPRESSION "\"file\":\"[^\"]*canción-曲\\.musicxml\",\"format\":\"musicxml\"")

# Notation font (ADR-0011): the SMuFL metadata in fonts/ next to elara-cli.
add_test(NAME cli.font COMMAND elara-cli --json font)
set_tests_properties(cli.font PROPERTIES
  PASS_REGULAR_EXPRESSION "\"name\":\"Bravura\",\"version\":\"1\\.482\",.*\"described\":150,\"missing\":\\[\\],\"defaults\":{\"staffLineThickness\":0\\.13,\"stemThickness\":0\\.12,")

add_test(NAME cli.font_glyph COMMAND elara-cli --json font --glyph noteheadBlack)
set_tests_properties(cli.font_glyph PROPERTIES
  PASS_REGULAR_EXPRESSION "\"glyph\":\"noteheadBlack\",\"codepoint\":\"U\\+E0A4\",\"bbox\":{\"sw\":\\[0,-0\\.5\\],\"ne\":\\[1\\.18,0\\.5\\]},\"advanceWidth\":1\\.18,\"anchors\":{\"stemUpSE\":\\[1\\.18,0\\.168\\],\"stemDownNW\":\\[0,-0\\.168\\]")

add_test(NAME cli.font_rejects_unknown_glyph COMMAND elara-cli font --glyph noSuchGlyph)
set_tests_properties(cli.font_rejects_unknown_glyph PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.font_rejects_missing_metadata
  COMMAND elara-cli font --metadata "${CMAKE_CURRENT_BINARY_DIR}/no-such-metadata.json")
set_tests_properties(cli.font_rejects_missing_metadata PROPERTIES WILL_FAIL TRUE)

# Notation layout (ADR-0012): one staff as a display list, or as SVG.
add_test(NAME cli.render COMMAND elara-cli --json render "${ELARA_CORPUS}/musicxml/melody.musicxml")
set_tests_properties(cli.render PROPERTIES
  PASS_REGULAR_EXPRESSION "\"track\":0,\"staff\":0,\"first\":0,\"count\":4,\"svg\":null,.*\"counts\":\\{\"staffLine\":5,\"ledgerLine\":1,\"barline\":5,\"clef\":1,\"keySignature\":1,\"timeSignature\":4,\"notehead\":10,\"accidental\":2,")

# Where the notes of each measure start, as an editor finds its beats.
add_test(NAME cli.render_columns
  COMMAND elara-cli --json render "${ELARA_CORPUS}/musicxml/melody.musicxml" --count 1)
set_tests_properties(cli.render_columns PROPERTIES
  PASS_REGULAR_EXPRESSION "\"columns\":\\[\\{\"measure\":0,\"start\":\"0\",\"x\":[0-9.]+\\},\\{\"measure\":0,\"start\":\"1/4\",")

add_test(NAME cli.render_drums COMMAND elara-cli --json render "${ELARA_CORPUS}/musicxml/drums.musicxml")
set_tests_properties(cli.render_drums PROPERTIES
  PASS_REGULAR_EXPRESSION "\"notehead\":5,\"accidental\":0,.*\"glyph\":\"unpitchedPercussionClef1\",\"role\":\"clef\"")

# A piano's two staves are a grand staff: one brace joins them (ADR-0073).
add_test(NAME cli.render_grand_staff
  COMMAND elara-cli --json render "${ELARA_CORPUS}/musicxml/piano-voices.musicxml" --tracks 0)
set_tests_properties(cli.render_grand_staff PROPERTIES
  PASS_REGULAR_EXPRESSION "\"section\":0,\"brace\":1,\"arpeggio\":0,\"hairpin\":0,\"chord\":1,\"beatText\":1,\"lyric\":1,\"fermata\":0,\"octaveLine\":0,\"ornament\":0,\"pedal\":0,\"fingering\":0,\"parenthesis\":0,\"tuning\":0,\"sound\":0\}.*\"glyph\":\"brace\",\"role\":\"brace\"")

# A strummed piano chord is rolled: an arpeggio line left of it on each staff
# of the grand staff, not an arrow above (ADR-0076).
add_test(NAME cli.render_arpeggio
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/piano.gp5" --tracks 0 --count 1)
set_tests_properties(cli.render_arpeggio PROPERTIES
  PASS_REGULAR_EXPRESSION "\"technique\":0,.*\"brace\":1,\"arpeggio\":[1-9][0-9]*,\"hairpin\":0,\"chord\":0,\"beatText\":0,\"lyric\":0,\"fermata\":0,\"octaveLine\":0,\"ornament\":0,\"pedal\":0,\"fingering\":0,\"parenthesis\":0,\"tuning\":0,\"sound\":0\}.*\"role\":\"arpeggio\"")

# Hairpins are wedges under the staff (ADR-0078): the crescendo of bar 1 and the
# diminuendo of bar 3 of the guitar techniques, two lines each.
add_test(NAME cli.render_hairpins
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --view both)
set_tests_properties(cli.render_hairpins PROPERTIES
  PASS_REGULAR_EXPRESSION "\"arpeggio\":0,\"hairpin\":4,\"chord\":55,\"beatText\":0,\"lyric\":0,\"fermata\":0,\"octaveLine\":0,\"ornament\":0,\"pedal\":0,\"fingering\":0,\"parenthesis\":0,\"tuning\":0,\"sound\":0\}.*\"role\":\"hairpin\",\"measure\":0,.*\"role\":\"hairpin\",\"measure\":2,")

add_test(NAME cli.render_svg
  COMMAND elara-cli render "${ELARA_CORPUS}/musicxml/melody.musicxml" --first 2 --count 1
          --svg "${CMAKE_CURRENT_BINARY_DIR}/melody-measure-3.svg")
set_tests_properties(cli.render_svg PROPERTIES
  PASS_REGULAR_EXPRESSION "measures 2 to 2 of 4.*saved .*melody-measure-3\\.svg"
  FIXTURES_SETUP cli_rendered)
add_test(NAME cli.render_svg_content
  COMMAND "${CMAKE_COMMAND}" -E cat "${CMAKE_CURRENT_BINARY_DIR}/melody-measure-3.svg")
set_tests_properties(cli.render_svg_content PROPERTIES
  PASS_REGULAR_EXPRESSION "@font-face\\{font-family:\"Bravura\";src:url\\(\"[^\"]*fonts/Bravura\\.otf\".*<text class=\"keySignature\""
  FIXTURES_REQUIRED cli_rendered)

add_test(NAME cli.render_rejects_missing_track
  COMMAND elara-cli render "${ELARA_CORPUS}/musicxml/melody.musicxml" --track 3)
set_tests_properties(cli.render_rejects_missing_track PROPERTIES WILL_FAIL TRUE)

# Tablature of a fretted staff, alone or under its standard notation.
add_test(NAME cli.render_tab
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --view tab)
set_tests_properties(cli.render_tab PROPERTIES
  PASS_REGULAR_EXPRESSION "\"view\":\"tab\",.*\"notehead\":0,\"accidental\":0,\"dot\":1,\"stem\":11,\"flag\":1,\"beam\":1,\"rest\":1,\"fretNumber\":12,\"tie\":0,\"slur\":1,\"technique\":4,\"bend\":3,\"slide\":1,\"vibrato\":6,.*\"staves\":\\[{\"track\":0,\"staff\":0,\"view\":\"tablature\",\"x\":0,\"y\":0,\"width\":[1-9][0-9.]*,\"height\":7\\.5,\"lines\":6}\\].*\"texts\":\\[{\"text\":\"0\",\"role\":\"fretNumber\",.*{\"text\":\"<12>\",.*{\"text\":\"P\\.M\\.\",.*{\"text\":\"full\",\"role\":\"bend\"")

add_test(NAME cli.render_both
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --view both)
set_tests_properties(cli.render_both PROPERTIES
  PASS_REGULAR_EXPRESSION "\"notehead\":12,.*\"rest\":1,\"fretNumber\":12,\"tie\":1,.*\"articulation\":2,\"measureNumber\":0,\"credit\":0,\"trackName\":0,\"repeat\":9,\"volta\":7,\"tuplet\":1,\"tempo\":4,\"dynamic\":3,\"navigation\":0,\"section\":0,\"brace\":0,\"arpeggio\":0,\"hairpin\":4,\"chord\":55,\"beatText\":0,\"lyric\":0,\"fermata\":0,\"octaveLine\":0,\"ornament\":0,\"pedal\":0,\"fingering\":0,\"parenthesis\":0,\"tuning\":0,\"sound\":0},\"systems\":\\[{\"firstMeasure\":0,\"measureCount\":3,\"x\":0,\"y\":0,.*\"staves\":\\[{\"track\":0,\"staff\":0,\"view\":\"standard\",\"x\":0,\"y\":0,\"width\":[1-9][0-9.]*,\"height\":4,\"lines\":5},{\"track\":0,\"staff\":0,\"view\":\"tablature\",\"x\":0,\"y\":[1-9][0-9.]*,\"width\":[1-9][0-9.]*,\"height\":7\\.5,\"lines\":6}\\]")

add_test(NAME cli.render_tab_svg
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --view both
          --svg "${CMAKE_CURRENT_BINARY_DIR}/guitar-techniques-tab.svg")
set_tests_properties(cli.render_tab_svg PROPERTIES FIXTURES_SETUP cli_rendered_tab
  PASS_REGULAR_EXPRESSION "\\(both\\), measures 0 to 2 of 3")

add_test(NAME cli.render_tab_svg_content
  COMMAND ${CMAKE_COMMAND} -E cat "${CMAKE_CURRENT_BINARY_DIR}/guitar-techniques-tab.svg")
set_tests_properties(cli.render_tab_svg_content PROPERTIES FIXTURES_REQUIRED cli_rendered_tab
  PASS_REGULAR_EXPRESSION "<rect class=\"knockout\"[^>]*fill=\"white\".*<text class=\"t fretNumber\"[^>]*text-anchor=\"middle\"[^>]*>0</text>.*<path class=\"tie\".*<polygon class=\"bend\"")

add_test(NAME cli.render_rejects_tab_without_tuning
  COMMAND elara-cli render "${ELARA_CORPUS}/musicxml/melody.musicxml" --view tab)
set_tests_properties(cli.render_rejects_tab_without_tuning PROPERTIES WILL_FAIL TRUE)

# Systems on pages (ADR-0014): page size from the paper and the staff space,
# whole tracks, one SVG per page.
add_test(NAME cli.render_page
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --view both
          --layout page --paper letter --staff-space 2)
set_tests_properties(cli.render_page PROPERTIES
  PASS_REGULAR_EXPRESSION "\"view\":\"both\",\"layout\":\"page\",\"pages\":\\[{\"width\":107\\.95,\"top\":0,\"bottom\":139\\.7,.*\"credit\":[1-9].*\"systems\":\\[{\"firstMeasure\":0,\"measureCount\":3,\"x\":7\\.5,")

add_test(NAME cli.render_scroll
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --layout scroll
          --width 40 --no-credits)
set_tests_properties(cli.render_scroll PROPERTIES
  PASS_REGULAR_EXPRESSION "\"layout\":\"scroll\",\"pages\":\\[{\"width\":40,\"top\":0,.*\"measureNumber\":[1-9][0-9]*,\"credit\":0,.*\"systems\":\\[{\"firstMeasure\":0,.*{\"firstMeasure\":[1-9]")

# The endless page cut into strips between systems (ADR-0057): the first system,
# tall with its hairpin, fills the first strip, and the second strip holds the
# other two whole; one SVG per strip.
add_test(NAME cli.render_strips
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --layout strips
          --width 40 --strip-height 68 --no-credits)
set_tests_properties(cli.render_strips PROPERTIES
  PASS_REGULAR_EXPRESSION "\"layout\":\"strips\",\"pages\":\\[{\"width\":40,\"top\":0,\"bottom\":[0-9.]+,\"counts\":{[^}]*},\"systems\":\\[{\"firstMeasure\":0,[^{]*}\\],\"staves\".*},{\"width\":40,\"top\":0,\"bottom\":[0-9.]+,\"counts\":{[^}]*},\"systems\":\\[{\"firstMeasure\":1,[^{]*{\"firstMeasure\":2,[^{]*}\\],\"staves\"")
add_test(NAME cli.render_strips_svg
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --layout strips
          --width 40 --strip-height 68 --no-credits
          --svg "${CMAKE_CURRENT_BINARY_DIR}/strips.svg")
set_tests_properties(cli.render_strips_svg PROPERTIES
  PASS_REGULAR_EXPRESSION "measures 0 to 2 of 3: 3 systems on 2 strips.*saved .*strips-1\\.svg.*saved .*strips-2\\.svg")
add_test(NAME cli.render_rejects_flat_strips
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --layout strips
          --strip-height 0)
set_tests_properties(cli.render_rejects_flat_strips PROPERTIES WILL_FAIL TRUE)

add_test(NAME cli.render_tracks_pages
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/band.gp" --tracks all --layout page
          --staff-space 6 --svg "${CMAKE_CURRENT_BINARY_DIR}/band-pages.svg")
set_tests_properties(cli.render_tracks_pages PROPERTIES FIXTURES_SETUP cli_rendered_pages
  PASS_REGULAR_EXPRESSION "5 staves \\(standard\\), measures 0 to 1 of 2: 2 systems on 2 pages.*trackName 4.*saved .*band-pages-1\\.svg.*saved .*band-pages-2\\.svg")
add_test(NAME cli.render_tracks_pages_content
  COMMAND ${CMAKE_COMMAND} -E cat "${CMAKE_CURRENT_BINARY_DIR}/band-pages-1.svg")
set_tests_properties(cli.render_tracks_pages_content PROPERTIES FIXTURES_REQUIRED cli_rendered_pages
  PASS_REGULAR_EXPRESSION "viewBox=\"0 0 35 49\\.5\".*<text class=\"t credit\"[^>]*>Corpus Band</text>.*<text class=\"t trackName\"")

# The staff space follows the staves shown (ADR-0171): six guitars in notation
# over tablature get the least share of it, the same six in notation alone or
# one of them keep it all, and only --fit-staves reports it.
set(ELARA_CLI_SIX_GUITARS "${CMAKE_CURRENT_BINARY_DIR}/cli-six-guitars.elara")
add_test(NAME cli.make_six_guitars
  COMMAND elara-cli edit --out "${ELARA_CLI_SIX_GUITARS}" "add-track electric-guitar"
    "add-track electric-guitar" "add-track electric-guitar" "add-track electric-guitar"
    "add-track electric-guitar" "add-track electric-guitar" "append-measures 16")
set_tests_properties(cli.make_six_guitars PROPERTIES FIXTURES_SETUP cli_six_guitars)
add_test(NAME cli.render_fit_staves
  COMMAND elara-cli --json render "${ELARA_CLI_SIX_GUITARS}" --tracks all --view both
          --layout page --fit-staves)
add_test(NAME cli.render_fit_staves_standard
  COMMAND elara-cli --json render "${ELARA_CLI_SIX_GUITARS}" --tracks all --layout page
          --fit-staves)
add_test(NAME cli.render_fit_staves_one_track
  COMMAND elara-cli render "${ELARA_CLI_SIX_GUITARS}" --tracks 0 --view both --layout page
          --fit-staves)
add_test(NAME cli.render_without_fit_staves
  COMMAND elara-cli --json render "${ELARA_CLI_SIX_GUITARS}" --tracks all --view both
          --layout page)
set_tests_properties(cli.render_fit_staves cli.render_fit_staves_standard
  cli.render_fit_staves_one_track cli.render_without_fit_staves PROPERTIES
  FIXTURES_REQUIRED cli_six_guitars)
set_tests_properties(cli.render_fit_staves PROPERTIES
  PASS_REGULAR_EXPRESSION "\"layout\":\"page\",\"staffSpace\":1\\.05,")
set_tests_properties(cli.render_fit_staves_standard PROPERTIES
  PASS_REGULAR_EXPRESSION "\"layout\":\"page\",\"staffSpace\":1\\.75,")
set_tests_properties(cli.render_fit_staves_one_track PROPERTIES
  PASS_REGULAR_EXPRESSION "2 staves \\(both\\).*[\r\n]+  staff space 1\\.75 mm")
set_tests_properties(cli.render_without_fit_staves PROPERTIES
  PASS_REGULAR_EXPRESSION "\"layout\":\"page\",\"pages\":"
  FAIL_REGULAR_EXPRESSION "staffSpace")

add_test(NAME cli.render_rejects_tracks_with_track
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/band.gp" --tracks 0 --track 1)
set_tests_properties(cli.render_rejects_tracks_with_track PROPERTIES WILL_FAIL TRUE)
add_test(NAME cli.render_rejects_bad_tracks
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/band.gp" --tracks 9)
set_tests_properties(cli.render_rejects_bad_tracks PROPERTIES WILL_FAIL TRUE)

# PDF (ADR-0074): every page in one document, the glyphs drawn from the font's
# outlines. The text before the first compressed stream is plain.
add_test(NAME cli.render_pdf
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/band.gp" --tracks all --layout page
          --staff-space 6 --pdf "${CMAKE_CURRENT_BINARY_DIR}/band-pages.pdf")
set_tests_properties(cli.render_pdf PROPERTIES FIXTURES_SETUP cli_rendered_pdf
  PASS_REGULAR_EXPRESSION "\"svg\":null,\"pdf\":\\{\"file\":\"[^\"]*band-pages\\.pdf\",\"pages\":2,\"bytes\":[1-9][0-9]+\\},")
add_test(NAME cli.render_pdf_content
  COMMAND ${CMAKE_COMMAND} -E cat "${CMAKE_CURRENT_BINARY_DIR}/band-pages.pdf")
set_tests_properties(cli.render_pdf_content PROPERTIES FIXTURES_REQUIRED cli_rendered_pdf
  PASS_REGULAR_EXPRESSION "^%PDF-1\\.7.*/Type /Pages /Kids \\[[0-9]+ 0 R [0-9]+ 0 R\\] /Count 2 >>.*/Title <FEFF0043006F0072007000750073002000420061006E0064>")
add_test(NAME cli.render_pdf_line
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/melody.gp3" --pdf "${CMAKE_CURRENT_BINARY_DIR}/melody.pdf")
set_tests_properties(cli.render_pdf_line PROPERTIES
  PASS_REGULAR_EXPRESSION "saved .*melody\\.pdf \\(1 page, [1-9][0-9]+ bytes\\)")
add_test(NAME cli.render_pdf_rejects_unwritable
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/melody.gp3"
          --pdf "${CMAKE_CURRENT_BINARY_DIR}/no-such-folder/melody.pdf")
set_tests_properties(cli.render_pdf_rejects_unwritable PROPERTIES WILL_FAIL TRUE)
# Metadata without its OpenType font next to it: SVG still works, PDF cannot.
file(COPY "${ELARA_FONT_DIR}/Bravura.json" DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/metadata-only")
add_test(NAME cli.render_pdf_needs_the_font
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/melody.gp3"
          --metadata "${CMAKE_CURRENT_BINARY_DIR}/metadata-only/Bravura.json"
          --pdf "${CMAKE_CURRENT_BINARY_DIR}/metadata-only.pdf")
set_tests_properties(cli.render_pdf_needs_the_font PROPERTIES WILL_FAIL TRUE)

# Snapshot tests: every corpus file imported with --json must give what
# tests/snapshots/import/<folder>/<name>.json holds. To refresh them after an
# intended change: ELARA_UPDATE_SNAPSHOTS=1 python scripts/elara.py test -R snapshot
find_package(Python3 REQUIRED COMPONENTS Interpreter)
file(GLOB _corpus_files CONFIGURE_DEPENDS
  "${ELARA_CORPUS}/musicxml/*.musicxml"
  "${ELARA_CORPUS}/musicxml/*.mxl"
  "${ELARA_CORPUS}/midi/*.mid"
  "${ELARA_CORPUS}/midi/*.kar"
  "${ELARA_CORPUS}/gp/*.gp"
  "${ELARA_CORPUS}/gp/*.gp[345]"
  "${ELARA_CORPUS}/gp/*.gpx"
  "${ELARA_CORPUS}/text/*.txt")
foreach(_file IN LISTS _corpus_files)
  file(RELATIVE_PATH _relative "${ELARA_CORPUS}" "${_file}")
  string(REGEX REPLACE "\.[^./]+$" "" _name "${_relative}")
  string(REGEX REPLACE "[/.-]" "_" _test "${_name}")
  add_test(NAME cli.snapshot_${_test}
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/check_snapshot.py"
            "$<TARGET_FILE:elara-cli>" "${_file}"
            "${CMAKE_CURRENT_SOURCE_DIR}/../snapshots/import/${_name}.json")
endforeach()

# Render snapshots: every corpus file laid out on A4 pages, all tracks as
# notation and tablature, must write the SVG that
# tests/snapshots/render/<folder>/<name>.svg holds (<name>-1.svg, -2.svg... for
# several pages); the guitar techniques also as notation only and as tablature
# only. Refreshed like the import snapshots.
set(_render_snapshots "${CMAKE_CURRENT_SOURCE_DIR}/../snapshots/render")
foreach(_file IN LISTS _corpus_files)
  file(RELATIVE_PATH _relative "${ELARA_CORPUS}" "${_file}")
  string(REGEX REPLACE "\.[^./]+$" "" _name "${_relative}")
  string(REGEX REPLACE "[/.-]" "_" _test "${_name}")
  add_test(NAME cli.render_snapshot_${_test}
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/check_render_snapshot.py"
            "$<TARGET_FILE:elara-cli>" "${_file}" "${_render_snapshots}/${_name}" --view both)
endforeach()
foreach(_view IN ITEMS standard tab)
  add_test(NAME cli.render_snapshot_gp_guitar_techniques_${_view}
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/check_render_snapshot.py"
            "$<TARGET_FILE:elara-cli>" "${ELARA_CORPUS}/gp/guitar-techniques.gp"
            "${_render_snapshots}/gp/guitar-techniques-${_view}" --view ${_view})
endforeach()

# The heavy-use measurement (scripts/usage.py) on tiny songs and the CLI only:
# it writes its songs, runs every CLI scenario once through the operating
# system's process counters and prints its table.
add_test(NAME cli.usage_script
  COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/scripts/usage.py"
          --bin "$<TARGET_FILE_DIR:elara-cli>" --no-app --tracks 2 --measures 4
          --huge-measures 8 --runs 1)
set_tests_properties(cli.usage_script PROPERTIES
  PASS_REGULAR_EXPRESSION "[\r\n]\\| cli: export huge as MIDI \\| [0-9.]+ \\|")

# The sequencer (ADR-0017): measures in play order with their times, notes and
# note events.
add_test(NAME cli.sequence_repeats
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/gp/guitar-techniques.gp")
set_tests_properties(cli.sequence_repeats PROPERTIES
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{\"measure\":0,\"start\":0,[^}]*},{\"measure\":1,[^}]*},{\"measure\":0,[^}]*},{\"measure\":1,[^}]*},{\"measure\":0,[^}]*},{\"measure\":2,[^}]*}\\],\"noteCount\":25,\"eventCount\":93}")
add_test(NAME cli.sequence_endings
  COMMAND elara-cli sequence "${ELARA_CORPUS}/gp/techniques.gp5")
set_tests_properties(cli.sequence_endings PROPERTIES
  PASS_REGULAR_EXPRESSION "played measures: 1 2 3 2 4\n5 measures, 23 notes, 69 events in 13\\.950 s")
# Signs and jumps read from Guitar Pro (ADR-0049): D.S. al Coda from a Guitar
# Pro 5 file, D.S.S. al Double Coda from GPIF.
add_test(NAME cli.sequence_dal_segno COMMAND elara-cli sequence "${ELARA_CORPUS}/gp/dal-segno.gp5")
set_tests_properties(cli.sequence_dal_segno PROPERTIES
  PASS_REGULAR_EXPRESSION "played measures: 1 2 3 4 2 3 5 6\n")
add_test(NAME cli.sequence_double_coda
  COMMAND elara-cli sequence "${ELARA_CORPUS}/gp/double-coda.gp")
set_tests_properties(cli.sequence_double_coda PROPERTIES
  PASS_REGULAR_EXPRESSION "played measures: 1 2 3 4 5 3 4 7\n")
# Measure repeats (ADR-0102): Guitar Pro's simile marks are kept, the repeated
# measures sound (4 + 4 + 4 + 4 + 4 + 4 + 1 notes) and show their signs on the
# notation and the tablature.
add_test(NAME cli.sequence_simile COMMAND elara-cli sequence "${ELARA_CORPUS}/gp/simile.gp")
set_tests_properties(cli.sequence_simile PROPERTIES
  PASS_REGULAR_EXPRESSION "7 measures, 25 notes, 50 events in 14\\.000 s")
add_test(NAME cli.import_simile COMMAND elara-cli --json import "${ELARA_CORPUS}/gp/simile.gp")
set_tests_properties(cli.import_simile PROPERTIES
  PASS_REGULAR_EXPRESSION "\"warnings\":\\[\\].*\"repeats\":\\[{\"measure\":1,\"repeat\":\"one\"},{\"measure\":4,\"repeat\":\"two-first\"},{\"measure\":5,\"repeat\":\"two-second\"}\\]")
add_test(NAME cli.render_simile
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/simile.gp" --view both)
set_tests_properties(cli.render_simile PROPERTIES PASS_REGULAR_EXPRESSION "\"repeat\":4,")
# To MusicXML and back: the signs come back, with no warnings.
set(ELARA_CLI_SIMILE "${CMAKE_CURRENT_BINARY_DIR}/cli-simile")
add_test(NAME cli.import_simile_saves_native
  COMMAND elara-cli import "${ELARA_CORPUS}/gp/simile.gp" --out "${ELARA_CLI_SIMILE}.elara" --force)
set_tests_properties(cli.import_simile_saves_native PROPERTIES FIXTURES_SETUP cli_simile_native)
add_test(NAME cli.export_simile_musicxml
  COMMAND elara-cli --json export "${ELARA_CLI_SIMILE}.elara" "${ELARA_CLI_SIMILE}.musicxml" --force)
set_tests_properties(cli.export_simile_musicxml PROPERTIES
  FIXTURES_REQUIRED cli_simile_native
  FIXTURES_SETUP cli_simile_musicxml
  PASS_REGULAR_EXPRESSION "\"warnings\":\\[\\]}")
add_test(NAME cli.import_simile_musicxml
  COMMAND elara-cli --json import "${ELARA_CLI_SIMILE}.musicxml")
set_tests_properties(cli.import_simile_musicxml PROPERTIES
  FIXTURES_REQUIRED cli_simile_musicxml
  PASS_REGULAR_EXPRESSION "\"warnings\":\\[\\].*\"repeats\":\\[{\"measure\":1,\"repeat\":\"one\"},{\"measure\":4,\"repeat\":\"two-first\"},{\"measure\":5,\"repeat\":\"two-second\"}\\]")
# Drawn above the staff: the segno and coda signs, "To Coda" and "D.S. al Coda".
add_test(NAME cli.render_navigation
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/dal-segno.gp5")
set_tests_properties(cli.render_navigation PROPERTIES
  PASS_REGULAR_EXPRESSION "\"navigation\":4,\"section\":0,\"brace\":0,\"arpeggio\":0,\"hairpin\":0,\"chord\":0,\"beatText\":0,\"lyric\":0,\"fermata\":0,\"octaveLine\":0,\"ornament\":0,\"pedal\":0,\"fingering\":0,\"parenthesis\":0,\"tuning\":0,\"sound\":0}")
# Sections drawn boxed above everything (ADR-0063): two names, four sides each.
add_test(NAME cli.render_sections
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/double-coda.gp")
set_tests_properties(cli.render_sections PROPERTIES
  PASS_REGULAR_EXPRESSION "\"section\":10,\"brace\":0,\"arpeggio\":0,\"hairpin\":0,\"chord\":0,\"beatText\":0,\"lyric\":0,\"fermata\":0,\"octaveLine\":0,\"ornament\":0,\"pedal\":0,\"fingering\":0,\"parenthesis\":0,\"tuning\":0,\"sound\":0}")
# ... and kept on the way to MusicXML: saved, exported, read back.
set(ELARA_CLI_DOUBLE_CODA "${CMAKE_CURRENT_BINARY_DIR}/cli-double-coda")
add_test(NAME cli.import_double_coda COMMAND elara-cli import "${ELARA_CORPUS}/gp/double-coda.gp"
  --out "${ELARA_CLI_DOUBLE_CODA}.elara" --force)
set_tests_properties(cli.import_double_coda PROPERTIES FIXTURES_SETUP cli_double_coda)
add_test(NAME cli.export_double_coda COMMAND elara-cli export "${ELARA_CLI_DOUBLE_CODA}.elara"
  "${ELARA_CLI_DOUBLE_CODA}.musicxml" --force)
set_tests_properties(cli.export_double_coda PROPERTIES
  FIXTURES_REQUIRED cli_double_coda FIXTURES_SETUP cli_double_coda_exported)
add_test(NAME cli.sequence_exported_double_coda
  COMMAND elara-cli sequence "${ELARA_CLI_DOUBLE_CODA}.musicxml")
set_tests_properties(cli.sequence_exported_double_coda PROPERTIES
  FIXTURES_REQUIRED cli_double_coda_exported
  PASS_REGULAR_EXPRESSION "played measures: 1 2 3 4 5 3 4 7\n")
add_test(NAME cli.sequence_events
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/musicxml/melody.musicxml" --notes --events)
set_tests_properties(cli.sequence_events PROPERTIES
  PASS_REGULAR_EXPRESSION "\"duration\":8\\.4,.*\"notes\":\\[{\"track\":0,\"staff\":0,\"voice\":0,\"pass\":0,\"measure\":0,\"beat\":0,\"note\":0,\"start\":0,\"end\":0\\.6,\"key\":60,\"velocity\":80},.*\"events\":\\[{\"time\":0,\"kind\":\"on\",\"track\":0,\"key\":60,\"velocity\":80},{\"time\":0\\.6,\"kind\":\"off\",\"track\":0,\"key\":60,\"velocity\":0},{\"time\":0\\.6,\"kind\":\"on\",\"track\":0,\"key\":62,")
# Articulations (ADR-0022): the palm mute, the natural harmonic that rings
# until its string is struck again in the next pass, the accented dead note
# (ff 112 + 16, at most 127) and the staccato note (half of the 0.75 s its
# grace note leaves it, ADR-0079), softer under its diminuendo (ADR-0078).
add_test(NAME cli.sequence_articulations
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/gp/guitar-techniques.gp" --notes --events)
set_tests_properties(cli.sequence_articulations PROPERTIES
  PASS_REGULAR_EXPRESSION "\"start\":0,\"end\":0\\.6,\"key\":40,\"velocity\":80,\"touch\":\"palm-mute\"}.*\"start\":1\\.8,\"end\":6\\.9,\"key\":73,\"velocity\":88,\"touch\":\"harmonic\"}.*\"start\":4\\.35,\"end\":5\\.1,\"key\":40,\"velocity\":127,\"touch\":\"dead\"}.*\"start\":12\\.975,\"end\":13\\.35,\"key\":57,\"velocity\":76}.*\"events\":\\[{\"time\":0,\"kind\":\"on\",\"track\":0,\"key\":40,\"velocity\":80,\"touch\":\"palm-mute\"}")
# Bends one after the other on the same string play as written: each note is
# picked again and bends from its own pitch, the bend and release comes back
# down, and the pre-bend starts bent. Harmonics with vibrato sound as
# harmonics and waver, the wide vibrato further.
add_test(NAME cli.sequence_reported_losses
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/gp/reported-losses.gp" --events)
set_tests_properties(cli.sequence_reported_losses PROPERTIES
  PASS_REGULAR_EXPRESSION "\"events\":\\[{\"time\":0,\"kind\":\"on\",\"track\":0,\"key\":62,[^}]*},{\"time\":0,\"kind\":\"pitch\",\"track\":0,\"key\":62,\"cents\":200,\"glide\":0\\.6667},.*{\"time\":0\\.6667,\"kind\":\"on\",\"track\":0,\"key\":62,[^}]*},{\"time\":0\\.6667,\"kind\":\"pitch\",\"track\":0,\"key\":62,\"cents\":200,\"glide\":0\\.6667},.*{\"time\":1\\.3333,\"kind\":\"on\",\"track\":0,\"key\":62,.*{\"time\":1\\.7333,\"kind\":\"pitch\",\"track\":0,\"key\":62,\"cents\":0,.*{\"time\":2,\"kind\":\"on\",\"track\":0,\"key\":62,[^}]*},{\"time\":2,\"kind\":\"pitch\",\"track\":0,\"key\":62,\"cents\":200,\"glide\":0},.*\"touch\":\"harmonic\"},{\"time\":2\\.6667,\"kind\":\"pitch\",\"track\":0,\"key\":76,\"cents\":20,.*\"touch\":\"harmonic\"},{\"time\":4,\"kind\":\"pitch\",\"track\":0,\"key\":76,\"cents\":50,")
# Pitch articulations (ADR-0023): the hammer-on in the triplet is not struck
# but joins the voice of the note before it a whole tone up (ADR-0070), and
# the shift slide goes up to the next note over the last half of the staccato
# note its grace note shortened (ADR-0079).
add_test(NAME cli.sequence_pitch
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/gp/guitar-techniques.gp" --notes --events)
set_tests_properties(cli.sequence_pitch PROPERTIES
  PASS_REGULAR_EXPRESSION "\"start\":0\\.8,\"end\":1,\"key\":49,\"velocity\":80,\"struck\":false}.*{\"time\":0\\.8,\"kind\":\"legato\",\"track\":0,\"key\":47,\"cents\":200,\"velocity\":80},{\"time\":1,\"kind\":\"off\",\"track\":0,\"key\":47,\"velocity\":0}.*{\"time\":13\\.1625,\"kind\":\"pitch\",\"track\":0,\"key\":57,\"cents\":200,\"glide\":0\\.1875}")
# Strums and tremolo picking (ADR-0025): the upstroke strikes the chord from
# its highest string, 0.01 s apart; the tremolo-picked quarter is struck every
# sixteenth, and its last attack picks up its slide out where the attack
# before it got to.
add_test(NAME cli.sequence_strums
  COMMAND elara-cli sequence "${ELARA_CORPUS}/gp/techniques.gp5" --events)
set_tests_properties(cli.sequence_strums PROPERTIES
  PASS_REGULAR_EXPRESSION "\n +10\\.950 on   track 0  key  68 velocity  96\n +10\\.960 on   track 0  key  64 velocity  96\n +10\\.970 on   track 0  key  59 velocity  96\n.*\n +12\\.637 off  track 0  key  71 velocity   0\n +12\\.637 on   track 0  key  71 velocity  96\n.*\n +13\\.012 pitch  track 0  key  71 cents   -31 glide 0\\.000\n")
add_test(NAME cli.render_audio_touches
  COMMAND elara-cli render-audio "${ELARA_CORPUS}/gp/guitar-techniques.gp" --tail 0 --events)
set_tests_properties(cli.render_audio_touches PROPERTIES
  PASS_REGULAR_EXPRESSION "\n +0 on   track 0  key  40 velocity  80  palm-mute\n.* on   track 0  key  73 velocity  88  harmonic\n.* on   track 0  key  40 velocity 127  dead\n")
# Hairpins ramp the velocity (ADR-0078): the crescendo of bar 1 leads from mf
# (80) to the forte of bar 2 (96), so its second quarter is struck halfway at
# 88; the diminuendo of bar 3 has no softer dynamic after it and falls one step
# (16), so its eighth, three quarters of the way, is struck at 68.
add_test(NAME cli.sequence_hairpins
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/gp/guitar-techniques.gp" --notes)
set_tests_properties(cli.sequence_hairpins PROPERTIES
  PASS_REGULAR_EXPRESSION "\"start\":1.2,\"end\":1.8,\"key\":59,\"velocity\":80\},\{[^}]*\"start\":1.8,\"end\":6.9,\"key\":73,\"velocity\":88,.*\"pass\":5,[^}]*\"start\":12.6,[^}]*\"velocity\":80\}.*\"pass\":5,[^}]*\"start\":13.725,\"end\":14.1,\"key\":59,\"velocity\":68\}")
# Grace notes (ADR-0079): the thirty-second before the last beat of the Guitar
# Pro 3 melody cuts the eighth before it short and the beat's open E is
# hammered on from it; the eighth grace before the first beat of the last
# measure of guitar-techniques.gp borrows no time from the measure before and
# delays its beat.
add_test(NAME cli.sequence_grace_before_beat
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/gp/melody.gp3" --notes)
set_tests_properties(cli.sequence_grace_before_beat PROPERTIES
  PASS_REGULAR_EXPRESSION "\"start\":4\\.4,\"end\":4\\.7,\"key\":45,\"velocity\":96\},\{[^}]*\"start\":4\\.7,\"end\":4\\.8,\"key\":43,\"velocity\":96\},\{[^}]*\"start\":4\\.8,\"end\":5\\.6,\"key\":40,\"velocity\":96,\"struck\":false\}")
add_test(NAME cli.sequence_grace_on_measure_start
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/gp/guitar-techniques.gp" --notes)
set_tests_properties(cli.sequence_grace_on_measure_start PROPERTIES
  PASS_REGULAR_EXPRESSION "\"pass\":5,\"measure\":2,\"beat\":0,\"grace\":0,\"note\":0,\"string\":4,\"start\":12\\.6,\"end\":12\\.975,\"key\":59,\"velocity\":80\},\{[^}]*\"pass\":5,\"measure\":2,\"beat\":0,\"note\":0,\"string\":4,\"start\":12\\.975,\"end\":13\\.35,\"key\":57,")
# Each played note knows where it is written (ADR-0211): the palm-muted E on
# the sixth string, struck in the first and the third pass of measure 1; the
# hammer-on of the third beat, played without a new attack, at its own place
# on the fifth string; a simile measure plays the notes of the measure it
# repeats, which is where they are written.
add_test(NAME cli.sequence_written_places
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/gp/guitar-techniques.gp" --notes)
set_tests_properties(cli.sequence_written_places PROPERTIES
  PASS_REGULAR_EXPRESSION "\"notes\":\\[{\"track\":0,\"staff\":0,\"voice\":0,\"pass\":0,\"measure\":0,\"beat\":0,\"note\":0,\"string\":6,\"start\":0,[^}]*},{[^}]*\"pass\":0,\"measure\":0,\"beat\":1,\"note\":0,\"string\":5,[^}]*},{[^}]*\"pass\":0,\"measure\":0,\"beat\":2,\"note\":0,\"string\":5,[^}]*\"struck\":false}.*{\"track\":0,\"staff\":0,\"voice\":0,\"pass\":2,\"measure\":0,\"beat\":0,\"note\":0,\"string\":6,\"start\":5\\.1,")
add_test(NAME cli.sequence_written_places_simile
  COMMAND elara-cli sequence "${ELARA_CORPUS}/gp/simile.gp" --notes)
set_tests_properties(cli.sequence_written_places_simile PROPERTIES
  PASS_REGULAR_EXPRESSION "\n +2\\.000 +2\\.500  track 0 staff 0 voice 0  measure 1 beat 1 note 1 string 5  key  48 velocity  80\n")
add_test(NAME cli.sequence_rejects_missing_file
  COMMAND elara-cli sequence "${ELARA_CORPUS}/missing.gp")
set_tests_properties(cli.sequence_rejects_missing_file PROPERTIES WILL_FAIL TRUE)
# Practice playback (ADR-0024): half speed doubles every time; the metronome
# clicks every beat of band.gp (two 4/4 measures at quarter = 90) on a fifth
# track, a high block on each first beat.
add_test(NAME cli.sequence_speed
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/musicxml/melody.musicxml" --speed 50)
set_tests_properties(cli.sequence_speed PROPERTIES
  PASS_REGULAR_EXPRESSION "\"duration\":16\\.8,\"speed\":0\\.5,\"metronome\":false,\"measures\":\\[{\"measure\":0,\"start\":0,\"end\":4\\.8}")
add_test(NAME cli.sequence_metronome
  COMMAND elara-cli sequence "${ELARA_CORPUS}/gp/band.gp" --metronome --events)
set_tests_properties(cli.sequence_metronome PROPERTIES
  PASS_REGULAR_EXPRESSION "112 events in 5\\.333 s\nat 100 % speed, metronome on track 4\n.*\n +0\\.000 on   track 4  key  76 velocity 100\n.*\n +0\\.667 on   track 4  key  77 velocity  80\n.*\n +2\\.667 on   track 4  key  76 velocity 100\n")
add_test(NAME cli.render_audio_metronome
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/musicxml/melody.musicxml" --tail 0
          --metronome --speed 200)
set_tests_properties(cli.render_audio_metronome PROPERTIES
  PASS_REGULAR_EXPRESSION "\"seconds\":4\\.2,.*\"eventCount\":4[0-9],\"speed\":2,\"metronome\":true}")
add_test(NAME cli.sequence_rejects_speed
  COMMAND elara-cli sequence "${ELARA_CORPUS}/musicxml/melody.musicxml" --speed 300)
set_tests_properties(cli.sequence_rejects_speed PROPERTIES WILL_FAIL TRUE)

# The built-in synthesizer, offline (ADR-0018). melody.musicxml lasts 8.4 s;
# with the default 2 s tail that is 10.4 s, 499200 frames at 48 kHz.
set(_melody_wav "${CMAKE_CURRENT_BINARY_DIR}/melody.wav")
add_test(NAME cli.render_audio_events
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/musicxml/melody.musicxml"
          --out "${_melody_wav}" --events)
set_tests_properties(cli.render_audio_events PROPERTIES
  PASS_REGULAR_EXPRESSION "\"sampleRate\":48000,\"channels\":2,\"frames\":499200,\"seconds\":10\\.4,\"peak\":0\\.[0-9]*[1-9][0-9]*,\"rms\":0\\.[0-9]+,\"tracks\":\\[{\"track\":0,\"name\":\"Flute\",\"timbre\":\"wind\",\"sound\":\"wind\"}\\],\"eventCount\":20,\"events\":\\[{\"frame\":0,\"kind\":\"on\",\"track\":0,\"key\":60,\"velocity\":80},{\"frame\":28800,\"kind\":\"off\",\"track\":0,\"key\":60,\"velocity\":0},{\"frame\":28800,\"kind\":\"on\",\"track\":0,\"key\":62,"
  FIXTURES_SETUP melody_wav)
# 44-byte header + 499200 stereo 16-bit frames.
add_test(NAME cli.render_audio_file
  COMMAND "${CMAKE_COMMAND}" -DFILE=${_melody_wav} -DEXPECTED_SIZE=1996844
          -P "${CMAKE_CURRENT_SOURCE_DIR}/check_file_size.cmake")
set_tests_properties(cli.render_audio_file PROPERTIES FIXTURES_REQUIRED melody_wav)
add_test(NAME cli.render_audio_band
  COMMAND elara-cli render-audio "${ELARA_CORPUS}/gp/band.gp" --sample-rate 44100 --tail 1)
set_tests_properties(cli.render_audio_band PROPERTIES
  PASS_REGULAR_EXPRESSION "rendered 6\\.333 s \\(279300 frames @ 44100 Hz, stereo\\), peak 0\\.[0-9]+, rms 0\\.[0-9]+, 96 events\n  track 1 Bass: bass\n  track 2 Piano: piano\n  track 3 Drums: drums\n  track 4 Clarinet: wind\n")
# WAV of 24 bits and of 32-bit floats (ADR-0210): melody.musicxml's 8.4 s
# without a tail are 403200 stereo frames, 3 or 4 bytes a sample.
set(_melody24_wav "${CMAKE_CURRENT_BINARY_DIR}/melody24.wav")
add_test(NAME cli.render_audio_24_bits
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/musicxml/melody.musicxml" --tail 0
          --format wav24 --out "${_melody24_wav}")
set_tests_properties(cli.render_audio_24_bits PROPERTIES
  PASS_REGULAR_EXPRESSION "\"format\":\"wav24\",\"bits\":24,\"dither\":true,\"range\":null,\"files\":\\[{\"path\":\"[^\"]*melody24\\.wav\",\"track\":null,\"name\":\"\",\"frames\":403200,.*\"frames\":403200,\"seconds\":8\\.4,"
  FIXTURES_SETUP melody24_wav)
add_test(NAME cli.render_audio_24_bits_file
  COMMAND "${CMAKE_COMMAND}" -DFILE=${_melody24_wav} -DEXPECTED_SIZE=2419244
          -P "${CMAKE_CURRENT_SOURCE_DIR}/check_file_size.cmake")
set_tests_properties(cli.render_audio_24_bits_file PROPERTIES FIXTURES_REQUIRED melody24_wav)
set(_melody32_wav "${CMAKE_CURRENT_BINARY_DIR}/melody32f.wav")
add_test(NAME cli.render_audio_float
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/musicxml/melody.musicxml" --tail 0
          --format wav32f --out "${_melody32_wav}")
set_tests_properties(cli.render_audio_float PROPERTIES
  PASS_REGULAR_EXPRESSION "\"format\":\"wav32f\",\"bits\":32,\"dither\":false,"
  FIXTURES_SETUP melody32_wav)
add_test(NAME cli.render_audio_float_file
  COMMAND "${CMAKE_COMMAND}" -DFILE=${_melody32_wav} -DEXPECTED_SIZE=3225644
          -P "${CMAKE_CURRENT_SOURCE_DIR}/check_file_size.cmake")
set_tests_properties(cli.render_audio_float_file PROPERTIES FIXTURES_REQUIRED melody32_wav)
add_test(NAME cli.render_audio_no_dither
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/musicxml/melody.musicxml" --tail 0
          --no-dither)
set_tests_properties(cli.render_audio_no_dither PROPERTIES
  PASS_REGULAR_EXPRESSION "\"format\":\"wav16\",\"bits\":16,\"dither\":false,")
# Stems: one file per track heard, beside --out and named after it and the
# track: band.gp's four, 5.333 s each.
add_test(NAME cli.render_audio_stems
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/gp/band.gp" --tail 0 --stems
          --out "${CMAKE_CURRENT_BINARY_DIR}/band.wav")
set_tests_properties(cli.render_audio_stems PROPERTIES
  PASS_REGULAR_EXPRESSION "\"files\":\\[{\"path\":\"[^\"]*band-1-Bass\\.wav\",\"track\":0,\"name\":\"Bass\",\"frames\":256000,\"peak\":0\\.[0-9]+,\"rms\":0\\.[0-9]+},{\"path\":\"[^\"]*band-2-Piano\\.wav\",\"track\":1,.*\"path\":\"[^\"]*band-3-Drums\\.wav\",\"track\":2,.*\"path\":\"[^\"]*band-4-Clarinet\\.wav\",\"track\":3,\"name\":\"Clarinet\",[^}]*}\\],\"soundFont\":null,")
add_test(NAME cli.render_audio_stems_need_out
  COMMAND elara-cli render-audio "${ELARA_CORPUS}/gp/band.gp" --stems)
set_tests_properties(cli.render_audio_stems_need_out PROPERTIES
  PASS_REGULAR_EXPRESSION "error: --stems needs --out")
add_test(NAME cli.render_audio_rejects_missing_file
  COMMAND elara-cli render-audio "${ELARA_CORPUS}/missing.gp")
set_tests_properties(cli.render_audio_rejects_missing_file PROPERTIES WILL_FAIL TRUE)
# SoundFonts (ADR-0043), with a test font of six presets that all play one sine
# wave: band.gp's bass, piano and drums find their General MIDI presets; its
# clarinet (program 71) has no reed in the font and plays its first program.
set(_test_font "${CMAKE_CURRENT_BINARY_DIR}/test-soundfont.sf2")
add_test(NAME cli.soundfont_write COMMAND elara_make_test_soundfont "${_test_font}")
set_tests_properties(cli.soundfont_write PROPERTIES FIXTURES_SETUP cli_soundfont)
add_test(NAME cli.soundfont COMMAND elara-cli --json soundfont "${_test_font}")
set_tests_properties(cli.soundfont PROPERTIES
  FIXTURES_REQUIRED cli_soundfont
  PASS_REGULAR_EXPRESSION "\"presetCount\":6,\"presets\":\\[{\"bank\":0,\"program\":0,\"name\":\"Test Piano\"},{\"bank\":0,\"program\":25,\"name\":\"Test Guitar\"},.*{\"bank\":128,\"program\":0,\"name\":\"Test Kit\"}\\]}")
add_test(NAME cli.soundfont_text COMMAND elara-cli soundfont "${_test_font}")
set_tests_properties(cli.soundfont_text PROPERTIES
  FIXTURES_REQUIRED cli_soundfont
  PASS_REGULAR_EXPRESSION ": 6 presets\n    0:  0  Test Piano\n    0: 25  Test Guitar\n")
add_test(NAME cli.soundfont_rejects_other_files
  COMMAND elara-cli soundfont "${ELARA_CORPUS}/gp/band.gp")
set_tests_properties(cli.soundfont_rejects_other_files PROPERTIES WILL_FAIL TRUE)
add_test(NAME cli.render_audio_soundfont
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/gp/band.gp" --tail 0
          --soundfont "${_test_font}")
set_tests_properties(cli.render_audio_soundfont PROPERTIES
  FIXTURES_REQUIRED cli_soundfont
  PASS_REGULAR_EXPRESSION "\"soundFont\":\"[^\"]*test-soundfont\\.sf2\",\"sfz\":\\[\\],\"sampleRate\":48000,.*\"peak\":0\\.[0-9]*[1-9][0-9]*,.*\"tracks\":\\[{\"track\":0,\"name\":\"Bass\",\"timbre\":\"bass\",\"sound\":\"Test Bass\"},{\"track\":1,\"name\":\"Piano\",\"timbre\":\"piano\",\"sound\":\"Test Piano\"},{\"track\":2,\"name\":\"Drums\",\"timbre\":\"drums\",\"sound\":\"Test Kit\"},{\"track\":3,\"name\":\"Clarinet\",\"timbre\":\"wind\",\"sound\":\"Test Piano\"}\\]")
add_test(NAME cli.render_audio_rejects_missing_soundfont
  COMMAND elara-cli render-audio "${ELARA_CORPUS}/gp/band.gp" --soundfont missing.sf2)
set_tests_properties(cli.render_audio_rejects_missing_soundfont PROPERTIES WILL_FAIL TRUE)

# SFZ instruments (ADR-0066), with a test guitar of two plucked samples, a map
# it includes, a release region and an opcode Elara does not play. It plays
# band.gp's bass, piano and clarinet; the drums stay on the built-in
# synthesizer, or on the SoundFont when there is one.
set(_test_sfz "${CMAKE_CURRENT_BINARY_DIR}/test-sfz/test-guitar.sfz")
add_test(NAME cli.sfz_write COMMAND elara_make_test_sfz "${CMAKE_CURRENT_BINARY_DIR}/test-sfz")
set_tests_properties(cli.sfz_write PROPERTIES FIXTURES_SETUP cli_sfz)
add_test(NAME cli.sfz COMMAND elara-cli --json sfz "${_test_sfz}")
set_tests_properties(cli.sfz PROPERTIES
  FIXTURES_REQUIRED cli_sfz
  PASS_REGULAR_EXPRESSION "\"name\":\"test-guitar\",\"regions\":3,\"samples\":2,\"sampleBytes\":176400,\"lowestKey\":0,\"highestKey\":127,\"missingSamples\":\\[\\],\"unknownOpcodes\":\\[\"lfoN_pitch_onccN\"\\],\"skippedHeaders\":\\[\\],\"techniques\":{\"palm-mute\":{\"cc\":70,\"label\":\"Muting\"},\"dead\":null,\"harmonic\":null,\"legato\":null},\"loadSeconds\":[0-9.e-]+}")
add_test(NAME cli.sfz_text COMMAND elara-cli sfz "${_test_sfz}")
set_tests_properties(cli.sfz_text PROPERTIES
  FIXTURES_REQUIRED cli_sfz
  PASS_REGULAR_EXPRESSION "^test-guitar: 3 regions over keys 0 to 127, 2 samples \\(0\\.2 MB\\) read in [0-9.]+ s\n  opcodes not played: lfoN_pitch_onccN\n  palm-mute: controller 70 \"Muting\"\n$")
# The same pluck as a FLAC sample: as many samples in memory as the WAV.
add_test(NAME cli.sfz_flac
  COMMAND elara-cli --json sfz "${CMAKE_CURRENT_BINARY_DIR}/test-sfz/test-flac.sfz")
set_tests_properties(cli.sfz_flac PROPERTIES
  FIXTURES_REQUIRED cli_sfz
  PASS_REGULAR_EXPRESSION "\"name\":\"test-flac\",\"regions\":1,\"samples\":1,\"sampleBytes\":88200,.*\"missingSamples\":\\[\\],")
add_test(NAME cli.render_audio_sfz_flac
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/gp/band.gp"
          --sfz "${CMAKE_CURRENT_BINARY_DIR}/test-sfz/test-flac.sfz")
set_tests_properties(cli.render_audio_sfz_flac PROPERTIES
  FIXTURES_REQUIRED cli_sfz
  PASS_REGULAR_EXPRESSION "\"peak\":0\\.[0-9]*[1-9][0-9]*,.*\"sound\":\"test-flac\"")
# Hammer-ons and pull-offs play the library's legato samples (ADR-0070): the
# test library names a keyswitch for them, an octave up. A D3 picked for an
# eighth and an E3 hammered on for a dotted half sound mostly an E4.
set(_legato_sfz "${CMAKE_CURRENT_BINARY_DIR}/test-sfz/test-legato.sfz")
set(_legato_song "${CMAKE_CURRENT_BINARY_DIR}/sfz-legato.elara")
set(_legato_wav "${CMAKE_CURRENT_BINARY_DIR}/sfz-legato.wav")
add_test(NAME cli.sfz_legato COMMAND elara-cli --json sfz "${_legato_sfz}")
set_tests_properties(cli.sfz_legato PROPERTIES
  FIXTURES_REQUIRED cli_sfz
  PASS_REGULAR_EXPRESSION "\"legato\":{\"keyswitch\":25,\"label\":\"Hammer-ons and pull-offs\"}")
add_test(NAME cli.sfz_legato_song
  COMMAND elara-cli edit --out "${_legato_song}" "add-track electric-guitar" "append-measures 1"
          "note 0 0 4 0 8" "note 0 0 4 2 2." "rest 0 0 8" "caret 0 0 1 4" "effect legato")
set_tests_properties(cli.sfz_legato_song PROPERTIES FIXTURES_SETUP cli_sfz_legato_song)
add_test(NAME cli.sfz_legato_events COMMAND elara-cli --json sequence "${_legato_song}" --events)
set_tests_properties(cli.sfz_legato_events PROPERTIES
  FIXTURES_REQUIRED cli_sfz_legato_song
  PASS_REGULAR_EXPRESSION "{\"time\":0,\"kind\":\"on\",\"track\":0,\"key\":50,\"velocity\":80},{\"time\":0\\.25,\"kind\":\"legato\",\"track\":0,\"key\":50,\"cents\":200,\"velocity\":80},{\"time\":1\\.75,\"kind\":\"off\"")
add_test(NAME cli.sfz_legato_render
  COMMAND elara-cli render-audio "${_legato_song}" --sfz "${_legato_sfz}" --out "${_legato_wav}")
set_tests_properties(cli.sfz_legato_render PROPERTIES
  FIXTURES_REQUIRED "cli_sfz;cli_sfz_legato_song"
  FIXTURES_SETUP cli_sfz_legato_wav)
add_test(NAME cli.sfz_legato_pitch COMMAND elara-cli --json tune "${_legato_wav}")
set_tests_properties(cli.sfz_legato_pitch PROPERTIES
  FIXTURES_REQUIRED cli_sfz_legato_wav
  PASS_REGULAR_EXPRESSION "\"note\":\"E4\",\"cents\":-?[0-9](\\.[0-9]+)?,")
add_test(NAME cli.sfz_rejects_other_files COMMAND elara-cli sfz "${ELARA_CORPUS}/gp/band.gp")
set_tests_properties(cli.sfz_rejects_other_files PROPERTIES WILL_FAIL TRUE)
add_test(NAME cli.render_audio_sfz
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/gp/band.gp" --sfz "${_test_sfz}")
set_tests_properties(cli.render_audio_sfz PROPERTIES
  FIXTURES_REQUIRED cli_sfz
  PASS_REGULAR_EXPRESSION "\"soundFont\":null,\"sfz\":\\[{\"file\":\"[^\"]*test-guitar\\.sfz\",\"tracks\":\"pitched\"}\\],\"sampleRate\":48000,.*\"peak\":0\\.[0-9]*[1-9][0-9]*,.*\"tracks\":\\[{\"track\":0,\"name\":\"Bass\",\"timbre\":\"bass\",\"sound\":\"test-guitar\"},{\"track\":1,\"name\":\"Piano\",\"timbre\":\"piano\",\"sound\":\"test-guitar\"},{\"track\":2,\"name\":\"Drums\",\"timbre\":\"drums\",\"sound\":\"drums\"},{\"track\":3,\"name\":\"Clarinet\",\"timbre\":\"wind\",\"sound\":\"test-guitar\"}\\]")
add_test(NAME cli.render_audio_sfz_and_soundfont
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/gp/band.gp" --sfz "${_test_sfz}"
          --soundfont "${_test_font}")
set_tests_properties(cli.render_audio_sfz_and_soundfont PROPERTIES
  FIXTURES_REQUIRED "cli_sfz;cli_soundfont"
  PASS_REGULAR_EXPRESSION "{\"track\":2,\"name\":\"Drums\",\"timbre\":\"drums\",\"sound\":\"Test Kit\"}")
# A distortion guitar's track plays the clean test guitar through a drive
# (ADR-0203), its sound named for both.
set(_driven_song "${CMAKE_CURRENT_BINARY_DIR}/sfz-driven.elara")
add_test(NAME cli.sfz_driven_song
  COMMAND elara-cli edit --out "${_driven_song}" "add-track distortion-guitar" "append-measures 1"
          "note 0 0 6 0 2" "note 0 0 6 3 2")
set_tests_properties(cli.sfz_driven_song PROPERTIES FIXTURES_SETUP cli_sfz_driven_song)
add_test(NAME cli.render_audio_sfz_driven
  COMMAND elara-cli --json render-audio "${_driven_song}" --sfz "${_test_sfz}")
set_tests_properties(cli.render_audio_sfz_driven PROPERTIES
  FIXTURES_REQUIRED "cli_sfz;cli_sfz_driven_song"
  PASS_REGULAR_EXPRESSION "\"peak\":0\\.[0-9]*[1-9][0-9]*,.*\"tracks\":\\[{\"track\":0,\"name\":\"Distortion Guitar\",\"timbre\":\"overdrive\",\"sound\":\"test-guitar \\+ distortion\"}\\]")
# A song of one D3 played on the test guitar sounds a D3: the sample of A2,
# read at 22050 Hz, is moved up five semitones and played at 48000 Hz.
set(_sfz_song "${CMAKE_CURRENT_BINARY_DIR}/sfz-d3.elara")
set(_sfz_song_wav "${CMAKE_CURRENT_BINARY_DIR}/sfz-d3.wav")
add_test(NAME cli.sfz_song
  COMMAND elara-cli edit --out "${_sfz_song}" "add-track electric-guitar" "append-measures 1"
          "note 0 0 4 0 1")
set_tests_properties(cli.sfz_song PROPERTIES FIXTURES_SETUP cli_sfz_song)
add_test(NAME cli.sfz_render_song
  COMMAND elara-cli render-audio "${_sfz_song}" --sfz "${_test_sfz}" --out "${_sfz_song_wav}")
set_tests_properties(cli.sfz_render_song PROPERTIES
  FIXTURES_REQUIRED "cli_sfz;cli_sfz_song"
  FIXTURES_SETUP cli_sfz_song_wav)
add_test(NAME cli.sfz_song_pitch COMMAND elara-cli --json tune "${_sfz_song_wav}")
set_tests_properties(cli.sfz_song_pitch PROPERTIES
  FIXTURES_REQUIRED cli_sfz_song_wav
  PASS_REGULAR_EXPRESSION "\"note\":\"D3\",\"cents\":-?0(\\.[0-9]+)?,")
# Two takes of each note, one picked at random per note (lorand, hirand): the
# D3 plays one of them, as loud as the library of one sample (both would
# reach about 0.53).
set(_takes_sfz "${CMAKE_CURRENT_BINARY_DIR}/test-sfz/test-takes.sfz")
add_test(NAME cli.sfz_takes COMMAND elara-cli --json sfz "${_takes_sfz}")
set_tests_properties(cli.sfz_takes PROPERTIES
  FIXTURES_REQUIRED cli_sfz
  PASS_REGULAR_EXPRESSION "\"name\":\"test-takes\",\"regions\":2,.*\"unknownOpcodes\":\\[\\],")
add_test(NAME cli.render_audio_sfz_takes
  COMMAND elara-cli --json render-audio "${_sfz_song}" --sfz "${_takes_sfz}")
set_tests_properties(cli.render_audio_sfz_takes PROPERTIES
  FIXTURES_REQUIRED "cli_sfz;cli_sfz_song"
  PASS_REGULAR_EXPRESSION "\"peak\":0\\.2[0-9]*,")
add_test(NAME cli.render_audio_sfz_basses
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/gp/band.gp" --sfz "basses=${_test_sfz}")
set_tests_properties(cli.render_audio_sfz_basses PROPERTIES
  FIXTURES_REQUIRED cli_sfz
  PASS_REGULAR_EXPRESSION "\"sfz\":\\[{\"file\":\"[^\"]*test-guitar\\.sfz\",\"tracks\":\"basses\"}\\],.*\"tracks\":\\[{\"track\":0,\"name\":\"Bass\",\"timbre\":\"bass\",\"sound\":\"test-guitar\"},{\"track\":1,\"name\":\"Piano\",\"timbre\":\"piano\",\"sound\":\"piano\"},{\"track\":2,\"name\":\"Drums\",\"timbre\":\"drums\",\"sound\":\"drums\"},{\"track\":3,\"name\":\"Clarinet\",\"timbre\":\"wind\",\"sound\":\"wind\"}\\]")
# A later instrument takes the tracks it is for from an earlier one.
add_test(NAME cli.render_audio_sfz_layers
  COMMAND elara-cli --json render-audio "${ELARA_CORPUS}/gp/band.gp" --soundfont "${_test_font}"
          --sfz "pitched=${_test_sfz}" --sfz "basses=${_test_sfz}")
set_tests_properties(cli.render_audio_sfz_layers PROPERTIES
  FIXTURES_REQUIRED "cli_sfz;cli_soundfont"
  PASS_REGULAR_EXPRESSION "\"tracks\":\"pitched\"},{\"file\":\"[^\"]*test-guitar\\.sfz\",\"tracks\":\"basses\"}\\],.*\"sound\":\"test-guitar\"},.*\"name\":\"Drums\",\"timbre\":\"drums\",\"sound\":\"Test Kit\"")
add_test(NAME cli.render_audio_rejects_unknown_sfz_tracks
  COMMAND elara-cli render-audio "${ELARA_CORPUS}/gp/band.gp" --sfz "drums=${_test_sfz}")
set_tests_properties(cli.render_audio_rejects_unknown_sfz_tracks PROPERTIES
  FIXTURES_REQUIRED cli_sfz
  WILL_FAIL TRUE)
add_test(NAME cli.render_audio_rejects_missing_sfz
  COMMAND elara-cli render-audio "${ELARA_CORPUS}/gp/band.gp" --sfz missing.sfz)
set_tests_properties(cli.render_audio_rejects_missing_sfz PROPERTIES WILL_FAIL TRUE)
# Playing needs an output device, which CI does not have; a missing file fails
# before the device is opened.
add_test(NAME cli.play_rejects_missing_file
  COMMAND elara-cli play "${ELARA_CORPUS}/missing.gp")
set_tests_properties(cli.play_rejects_missing_file PROPERTIES WILL_FAIL TRUE)
# An output device chosen by type and name, or by name alone (ADR-0122), must
# be there: a device no system has fails, naming it, before anything plays.
add_test(NAME cli.play_rejects_unknown_device
  COMMAND elara-cli play "${ELARA_CORPUS}/gp/band.gp" --device "Nowhere / No such device")
set_tests_properties(cli.play_rejects_unknown_device PROPERTIES
  PASS_REGULAR_EXPRESSION "error: no output device \"Nowhere / No such device\"")
add_test(NAME cli.tone_rejects_unknown_device
  COMMAND elara-cli tone --seconds 0.1 --device "No such device")
set_tests_properties(cli.tone_rejects_unknown_device PROPERTIES
  PASS_REGULAR_EXPRESSION "error: no output device \"No such device\"")
# Count-in and loop (ADR-0024): the count-in is a measure of beats where
# playback starts (melody.musicxml ends in 3/4 at quarter = 100; band.gp is
# 4/4 at quarter = 90, here at half speed). A loop must start before it ends,
# which play checks before it opens a device.
add_test(NAME cli.sequence_count_in
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/musicxml/melody.musicxml" --count-in-at 7)
set_tests_properties(cli.sequence_count_in PROPERTIES
  PASS_REGULAR_EXPRESSION "\"metronome\":false,\"countIn\":{\"clicks\":3,\"interval\":0\.6},\"measures\":")
add_test(NAME cli.sequence_count_in_text
  COMMAND elara-cli sequence "${ELARA_CORPUS}/gp/band.gp" --count-in-at 1 --speed 50)
set_tests_properties(cli.sequence_count_in_text PROPERTIES
  PASS_REGULAR_EXPRESSION "at 50 % speed\ncount-in at 1\.000 s: 4 clicks 1\.333 s apart\n")
add_test(NAME cli.play_rejects_reversed_loop
  COMMAND elara-cli play "${ELARA_CORPUS}/musicxml/melody.musicxml" --loop 2 1)
set_tests_properties(cli.play_rejects_reversed_loop PROPERTIES
  PASS_REGULAR_EXPRESSION "error: --loop needs its start before its end")

# The speed trainer (ADR-0195), rendered with no device: each pass at its
# speed, its loop the same place in the music (half of the first measure of
# melody.musicxml, 2.4 s at 100 %), played for as long as that loop lasts. The
# song of a pass at another speed is handed over while the pass before plays.
add_test(NAME cli.trainer
  COMMAND elara-cli --json trainer "${ELARA_CORPUS}/musicxml/melody.musicxml"
          --loop 0 2.4 --speeds 50 100 --step 25)
set_tests_properties(cli.trainer PROPERTIES
  PASS_REGULAR_EXPRESSION "\"trainer\":{\"from\":50,\"to\":100,\"step\":25,\"every\":1,\"length\":2},.*\"passes\":\\[{\"pass\":1,\"speed\":50,\"from\":0,\"to\":2\\.4,\"handedOver\":false,\"played\":2\\.4,\"peak\":0\\.[0-9]+},{\"pass\":2,\"speed\":75,\"from\":0,\"to\":1\\.[56][0-9]*,\"handedOver\":true,\"played\":1\\.[56][0-9]*,\"peak\":0\\.[0-9]+},{\"pass\":3,\"speed\":100,\"from\":0,\"to\":1\\.[12][0-9]*,\"handedOver\":true,\"played\":1\\.[12][0-9]*,\"peak\":0\\.[0-9]+}\\]}")
# Slowing down, two passes at each speed: the second measure, 2.4 s at 100 %.
add_test(NAME cli.trainer_text
  COMMAND elara-cli trainer "${ELARA_CORPUS}/musicxml/melody.musicxml"
          --loop 2.4 4.8 --speeds 100 80 --step 10 --every 2)
set_tests_properties(cli.trainer_text PROPERTIES
  PASS_REGULAR_EXPRESSION "trainer 100 % to 80 %, 10 % every 2 pass\\(es\\), 5 passes in 13\\.133 s\npass   1  100 %  loop 2\\.400 to 4\\.800 s, played 2\\.400 s\npass   2  100 %  loop 2\\.400 to 4\\.800 s, played 2\\.400 s\npass   3   90 %  loop 2\\.667 to 5\\.333 s, played 2\\.667 s, handed over\npass   4   90 %  loop 2\\.667 to 5\\.333 s, played 2\\.667 s\npass   5   80 %  loop 3\\.000 to 6\\.000 s, played 3\\.000 s, handed over\n")
# One speed, as many passes as asked for, with the metronome.
add_test(NAME cli.trainer_passes
  COMMAND elara-cli --json trainer "${ELARA_CORPUS}/gp/band.gp" --loop 0 1.5 --speeds 60 60
          --passes 2 --metronome)
set_tests_properties(cli.trainer_passes PROPERTIES
  PASS_REGULAR_EXPRESSION "\"length\":0},\"metronome\":true,.*\"seconds\":3,.*{\"pass\":2,\"speed\":60,\"from\":0,\"to\":1\\.5,\"handedOver\":false,\"played\":1\\.5,")
# Named loops (ADR-0197): saved with the song, one of a name it has
# replacing it; the trainer and play loop one by name from the first time its
# first measure plays. |: 0 :| 1 2 at 120 bpm, two seconds a measure: "Lick"
# (measures 0 to 1) holds the repeat, 0 to 6 s; "Last" is 6 to 8 s.
set(ELARA_CLI_LOOPS "${CMAKE_CURRENT_BINARY_DIR}/cli-named-loops.elara")
add_test(NAME cli.edit_saves_loops
  COMMAND elara-cli --json edit --out "${ELARA_CLI_LOOPS}" "add-track piano" "append-measures 3"
    "repeat 0 start end 2" "loop 1 2 Lick" "loop 2 2 Last" "loop 0 1 Lick")
set_tests_properties(cli.edit_saves_loops PROPERTIES
  FIXTURES_SETUP cli_named_loops
  PASS_REGULAR_EXPRESSION "\"loops\":\\[{\"name\":\"Lick\",\"first\":0,\"last\":1},{\"name\":\"Last\",\"first\":2,\"last\":2}\\],.*\"undo\":{\"count\":[0-9]+,\"next\":\"Save loop\"}")
add_test(NAME cli.dump_loops COMMAND elara-cli dump "${ELARA_CLI_LOOPS}")
set_tests_properties(cli.dump_loops PROPERTIES
  FIXTURES_REQUIRED cli_named_loops
  PASS_REGULAR_EXPRESSION "loop Lick: measures 0 to 1.*loop Last: measures 2 to 2")
add_test(NAME cli.trainer_named_loop
  COMMAND elara-cli --json trainer "${ELARA_CLI_LOOPS}" --loop-named Lick --speeds 100 100
          --passes 1)
set_tests_properties(cli.trainer_named_loop PROPERTIES
  FIXTURES_REQUIRED cli_named_loops
  PASS_REGULAR_EXPRESSION "\"passes\":\\[{\"pass\":1,\"speed\":100,\"from\":0,\"to\":6,")
add_test(NAME cli.trainer_named_loop_slower
  COMMAND elara-cli --json trainer "${ELARA_CLI_LOOPS}" --loop-named Last --speeds 50 50
          --passes 1)
set_tests_properties(cli.trainer_named_loop_slower PROPERTIES
  FIXTURES_REQUIRED cli_named_loops
  PASS_REGULAR_EXPRESSION "\"passes\":\\[{\"pass\":1,\"speed\":50,\"from\":12,\"to\":16,")
add_test(NAME cli.trainer_rejects_missing_loop_name
  COMMAND elara-cli trainer "${ELARA_CLI_LOOPS}" --loop-named Coda)
set_tests_properties(cli.trainer_rejects_missing_loop_name PROPERTIES
  FIXTURES_REQUIRED cli_named_loops
  PASS_REGULAR_EXPRESSION "error: the song has no loop named \"Coda\"")
# Export as audio (ADR-0210): a range of the song, rendered as playback plays
# it from its start, paused at its end; "Last" is 6 to 8 s, 96000 frames with
# no tail. Written measures 1 to 2 hold the repeat, 0 to 6 s.
add_test(NAME cli.render_audio_named_loop
  COMMAND elara-cli --json render-audio "${ELARA_CLI_LOOPS}" --loop-named Last --tail 0)
set_tests_properties(cli.render_audio_named_loop PROPERTIES
  FIXTURES_REQUIRED cli_named_loops
  PASS_REGULAR_EXPRESSION "\"range\":{\"from\":6,\"to\":8},\"files\":\\[\\],.*\"frames\":96000,\"seconds\":2,")
add_test(NAME cli.render_audio_measures
  COMMAND elara-cli --json render-audio "${ELARA_CLI_LOOPS}" --measures 1 2 --tail 1)
set_tests_properties(cli.render_audio_measures PROPERTIES
  FIXTURES_REQUIRED cli_named_loops
  PASS_REGULAR_EXPRESSION "\"range\":{\"from\":0,\"to\":6},.*\"frames\":336000,\"seconds\":7,")
add_test(NAME cli.render_audio_rejects_missing_loop_name
  COMMAND elara-cli render-audio "${ELARA_CLI_LOOPS}" --loop-named Coda)
set_tests_properties(cli.render_audio_rejects_missing_loop_name PROPERTIES
  FIXTURES_REQUIRED cli_named_loops
  PASS_REGULAR_EXPRESSION "error: the song has no loop named \"Coda\"")
add_test(NAME cli.render_audio_rejects_measures
  COMMAND elara-cli render-audio "${ELARA_CLI_LOOPS}" --measures 3 2)
set_tests_properties(cli.render_audio_rejects_measures PROPERTIES
  FIXTURES_REQUIRED cli_named_loops
  PASS_REGULAR_EXPRESSION "error: --measures needs 1 <= FIRST <= LAST <= 3")
add_test(NAME cli.render_audio_rejects_measures_and_loop
  COMMAND elara-cli render-audio "${ELARA_CLI_LOOPS}" --measures 1 2 --loop-named Last)
set_tests_properties(cli.render_audio_rejects_measures_and_loop PROPERTIES
  FIXTURES_REQUIRED cli_named_loops
  PASS_REGULAR_EXPRESSION "excludes")
add_test(NAME cli.trainer_needs_a_loop
  COMMAND elara-cli trainer "${ELARA_CORPUS}/musicxml/melody.musicxml")
set_tests_properties(cli.trainer_needs_a_loop PROPERTIES
  PASS_REGULAR_EXPRESSION "error: trainer needs --loop or --loop-named")
add_test(NAME cli.play_rejects_loop_and_name
  COMMAND elara-cli play "${ELARA_CORPUS}/musicxml/melody.musicxml" --loop 0 1 --loop-named A)
set_tests_properties(cli.play_rejects_loop_and_name PROPERTIES
  PASS_REGULAR_EXPRESSION "excludes")
add_test(NAME cli.edit_unloop
  COMMAND elara-cli edit "add-track piano" "append-measures 2" "loop 0 1 Riff" "unloop Riff")
set_tests_properties(cli.edit_unloop PROPERTIES
  PASS_REGULAR_EXPRESSION "undo: Remove loop")
set_tests_properties(cli.edit_unloop PROPERTIES
  FAIL_REGULAR_EXPRESSION "loop Riff")
add_test(NAME cli.edit_unloop_rejects_missing
  COMMAND elara-cli edit "add-track piano" "append-measures 2" "unloop Riff")
set_tests_properties(cli.edit_unloop_rejects_missing PROPERTIES
  PASS_REGULAR_EXPRESSION "unloop: no loop named Riff")
add_test(NAME cli.edit_loop_rejects_measures
  COMMAND elara-cli edit "add-track piano" "append-measures 2" "loop 1 2 Riff")
set_tests_properties(cli.edit_loop_rejects_measures PROPERTIES
  PASS_REGULAR_EXPRESSION "loop: no measures 1 to 2")
add_test(NAME cli.trainer_rejects_reversed_loop
  COMMAND elara-cli trainer "${ELARA_CORPUS}/musicxml/melody.musicxml" --loop 2 1)
set_tests_properties(cli.trainer_rejects_reversed_loop PROPERTIES
  PASS_REGULAR_EXPRESSION "error: --loop needs its start before its end")
add_test(NAME cli.trainer_rejects_loop_past_the_end
  COMMAND elara-cli trainer "${ELARA_CORPUS}/musicxml/melody.musicxml" --loop 20 30)
set_tests_properties(cli.trainer_rejects_loop_past_the_end PROPERTIES
  PASS_REGULAR_EXPRESSION "error: --loop must hold a tenth of a second of the song at least")
add_test(NAME cli.trainer_rejects_slow_speed
  COMMAND elara-cli trainer "${ELARA_CORPUS}/musicxml/melody.musicxml" --loop 1 2 --speeds 10 100)
set_tests_properties(cli.trainer_rejects_slow_speed PROPERTIES
  PASS_REGULAR_EXPRESSION "--speeds: Value 10 not in range")

# The playback cursor: guitar-techniques.gp plays measures 1 2 1 2 1 3, about
# 2.5 s each, so 6 s is in the third measure played, the first one written.
add_test(NAME cli.render_cursor_in_a_repeat
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --tracks all
          --layout page --cursor-at 6)
set_tests_properties(cli.render_cursor_in_a_repeat PROPERTIES
  PASS_REGULAR_EXPRESSION "\"cursor\":{\"seconds\":6,\"played\":2,\"measure\":0,\"page\":0,\"x\":[0-9.]+,\"y\":[0-9.]+,\"height\":4},\"pages\":\\[")
# The second measure played, the first time through measure 2, goes back to
# measure 1 (ADR-0198); 6 s, in the measure 2 follows, says nothing more.
add_test(NAME cli.render_cursor_jumps_back
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --tracks all
          --layout page --cursor-at 3.75)
set_tests_properties(cli.render_cursor_jumps_back PROPERTIES
  PASS_REGULAR_EXPRESSION "\"cursor\":{\"seconds\":3.75,\"played\":1,\"measure\":1,[^}]*\"height\":4,\"jumpsTo\":0},\"pages\":\\[")
add_test(NAME cli.render_cursor_jumps_back_text
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --cursor-at 3.75)
set_tests_properties(cli.render_cursor_jumps_back_text PROPERTIES
  PASS_REGULAR_EXPRESSION "cursor at 3.75 s: measure 2, page 1, x [0-9.]+, y [0-9.]+, then measure 1")
add_test(NAME cli.render_cursor_after_the_end
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --cursor-at 99)
set_tests_properties(cli.render_cursor_after_the_end PROPERTIES
  PASS_REGULAR_EXPRESSION "cursor at 99 s: after the end")

# A click where the cursor stood at 6 s (the second time through measure 1)
# starts playback on the same column the first time through: at 1 s.
add_test(NAME cli.render_time_at_a_note
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --tracks all
          --layout page --time-at 0 29.9 45.7)
set_tests_properties(cli.render_time_at_a_note PROPERTIES
  PASS_REGULAR_EXPRESSION "\"timeAt\":{\"page\":0,\"x\":29.9,\"y\":45.7,\"measure\":0,\"seconds\":1},\"pages\":\\[")
# The symbol drawn at a point of a page, of those that are edited where they
# are drawn (ADR-0130): the 3/4 that starts the third measure, with its
# measure, the box round its two numbers and its staff; a key signature by its
# name; and nothing in the page's corner.
add_test(NAME cli.render_symbol_at_a_time_signature
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --tracks all
          --layout page --symbol-at 0 54.6 45.5)
set_tests_properties(cli.render_symbol_at_a_time_signature PROPERTIES
  PASS_REGULAR_EXPRESSION "\"symbolAt\":{\"page\":0,\"x\":54.6,\"y\":45.5,\"role\":\"timeSignature\",\"measure\":2,\"box\":\\[[0-9.,]+\\],\"staff\":{\"track\":0,\"staff\":0}},\"pages\":\\[")
add_test(NAME cli.render_symbol_at_a_key_signature
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --tracks all
          --layout page --symbol-at 0 13.2 44)
set_tests_properties(cli.render_symbol_at_a_key_signature PROPERTIES
  PASS_REGULAR_EXPRESSION "symbol at page 1, x 13.2, y 44: keySignature of measure 1")
add_test(NAME cli.render_symbol_at_nothing
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --tracks all
          --layout page --symbol-at 0 1 1)
set_tests_properties(cli.render_symbol_at_nothing PROPERTIES
  PASS_REGULAR_EXPRESSION "symbol at page 1, x 1, y 1: none there")
# What the layout could not keep (ADR-0150): nothing on a corpus file, and
# measures wider than a page of huge staff spaces.
add_test(NAME cli.render_issues_none
  COMMAND elara-cli --json render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --tracks all
          --view both --layout page --issues)
set_tests_properties(cli.render_issues_none PROPERTIES
  PASS_REGULAR_EXPRESSION "\"issues\":\\[\\],\"pages\":\\[")
add_test(NAME cli.render_issues_measure_too_wide
  COMMAND elara-cli --json render "${ELARA_CORPUS}/musicxml/melody.musicxml" --layout page
          --staff-space 10 --issues)
set_tests_properties(cli.render_issues_measure_too_wide PROPERTIES
  PASS_REGULAR_EXPRESSION "\"issues\":\\[{\"kind\":\"measureTooWide\",\"page\":0,\"measure\":0,\"roles\":\\[\\],\"box\":\\[[0-9.,]+\\]}\\],\"pages\"")
# With --fit-staves the same measure gets smaller staff spaces, on a page as
# wide in millimetres, and fits it (ADR-0176): nothing is left to report.
add_test(NAME cli.render_fit_staves_wide_measure
  COMMAND elara-cli --json render "${ELARA_CORPUS}/musicxml/melody.musicxml" --layout page
          --staff-space 10 --fit-staves --issues)
set_tests_properties(cli.render_fit_staves_wide_measure PROPERTIES
  PASS_REGULAR_EXPRESSION "\"layout\":\"page\",\"staffSpace\":9\\.23,\"issues\":\\[\\],\"pages\"")
add_test(NAME cli.render_issues_text
  COMMAND elara-cli render "${ELARA_CORPUS}/musicxml/melody.musicxml" --layout page
          --staff-space 10 --issues)
set_tests_properties(cli.render_issues_text PROPERTIES
  PASS_REGULAR_EXPRESSION "issue: measure 1 on page 1 is [0-9.]+ staff spaces too wide")
add_test(NAME cli.render_issues_none_text
  COMMAND elara-cli render "${ELARA_CORPUS}/musicxml/melody.musicxml" --issues)
set_tests_properties(cli.render_issues_none_text PROPERTIES
  PASS_REGULAR_EXPRESSION "issues: none")
add_test(NAME cli.render_time_at_nothing
  COMMAND elara-cli render "${ELARA_CORPUS}/gp/guitar-techniques.gp" --time-at 0 1 1)
set_tests_properties(cli.render_time_at_nothing PROPERTIES
  PASS_REGULAR_EXPRESSION "time at page 1, x 1, y 1: no measure there")

# A song saved by a newer Elara (ADR-0139): dump says what saving here loses,
# edit says it on stderr, and the song it saves holds only what this Elara
# reads, under its own name.
set(ELARA_CLI_NEWER "${CMAKE_CURRENT_BINARY_DIR}/cli-newer.elara")
set(ELARA_CLI_NEWER_SAVED "${CMAKE_CURRENT_BINARY_DIR}/cli-newer-saved.elara")
add_test(NAME cli.newer_file
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/newer_elara.py"
          "${ELARA_CLI_CREDITS}" "${ELARA_CLI_NEWER}")
set_tests_properties(cli.newer_file PROPERTIES
  FIXTURES_REQUIRED cli_credits
  FIXTURES_SETUP cli_newer)
add_test(NAME cli.dump_newer_file COMMAND elara-cli --json dump "${ELARA_CLI_NEWER}")
set_tests_properties(cli.dump_newer_file PROPERTIES
  FIXTURES_REQUIRED cli_newer
  PASS_REGULAR_EXPRESSION "\"warnings\":\\[\"saved by Elara 99\\.0\\.0, newer than this one \\([^)]+\\): what it added is not shown, and saving here leaves it out\"\\],\"song\":{\"format\":\"elara\",\"formatVersion\":1,\"generator\":\"Elara [^\"]+\",\"info\":{\"title\":\"Etude\"")
add_test(NAME cli.dump_own_file COMMAND elara-cli --json dump "${ELARA_CLI_CREDITS}")
set_tests_properties(cli.dump_own_file PROPERTIES
  FIXTURES_REQUIRED cli_credits
  PASS_REGULAR_EXPRESSION "\"warnings\":\\[\\],\"song\":{")
add_test(NAME cli.edit_newer_file
  COMMAND elara-cli edit --in "${ELARA_CLI_NEWER}" --out "${ELARA_CLI_NEWER_SAVED}"
          "title Later")
set_tests_properties(cli.edit_newer_file PROPERTIES
  FIXTURES_REQUIRED cli_newer
  FIXTURES_SETUP cli_newer_saved
  PASS_REGULAR_EXPRESSION "warning: [^\n]*cli-newer\\.elara: saved by Elara 99\\.0\\.0, newer than this one")
add_test(NAME cli.dump_newer_file_saved COMMAND elara-cli --json dump "${ELARA_CLI_NEWER_SAVED}")
set_tests_properties(cli.dump_newer_file_saved PROPERTIES
  FIXTURES_REQUIRED cli_newer_saved
  PASS_REGULAR_EXPRESSION "\"warnings\":\\[\\],\"song\":{\"format\":\"elara\",\"formatVersion\":1,\"generator\":\"Elara [^\"]+\",\"info\":{\"title\":\"Later\",\"subtitle\":\"for two guitars\""
  FAIL_REGULAR_EXPRESSION "comingLater|99\\.0\\.0")

# Breaks (ADR-0152): the song's on its measures, a track's own on the track.
# Removing a measure before them moves them with their measures.
set(ELARA_CLI_BREAKS "${CMAKE_CURRENT_BINARY_DIR}/cli-breaks.elara")
add_test(NAME cli.edit_breaks
  COMMAND elara-cli --json edit --out "${ELARA_CLI_BREAKS}" "add-track electric-guitar"
    "add-track electric-guitar" "append-measures 8" "break 4 system" "break 6 page track 1"
    "break 5 keep track 1" "remove-measures 1")
set_tests_properties(cli.edit_breaks PROPERTIES
  FIXTURES_SETUP cli_breaks
  PASS_REGULAR_EXPRESSION "\"notes\":0},.*\"notes\":0,\"breaks\":\\[{\"measure\":4,\"break\":\"keep\"},{\"measure\":5,\"break\":\"page\"}\\]}\\],.*\"measures\":\\[{[^}]*},{[^}]*},{[^}]*},{[^}]*\"break\":\"system\"},.*\"undo\":{\"count\":7,\"next\":\"Remove measures\"}")
add_test(NAME cli.dump_breaks COMMAND elara-cli --json dump "${ELARA_CLI_BREAKS}")
set_tests_properties(cli.dump_breaks PROPERTIES
  FIXTURES_REQUIRED cli_breaks
  PASS_REGULAR_EXPRESSION "\"layout\":\\[{\"measure\":3,\"break\":\"system\"}\\],\"tracks\":\\[.*\"layout\":\\[{\"measure\":4,\"break\":\"keep\"},{\"measure\":5,\"break\":\"page\"}\\],\"staves\"")
# Removing the measure that holds a break removes it; undo brings it back.
add_test(NAME cli.edit_breaks_undo
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 4" "break 2 page"
    "remove-measures 2" undo)
set_tests_properties(cli.edit_breaks_undo PROPERTIES
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{[^}]*},{[^}]*},{[^}]*\"break\":\"page\"},{[^}]*}\\],")
add_test(NAME cli.edit_breaks_removed
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 4" "break 2 page"
    "remove-measures 2")
set_tests_properties(cli.edit_breaks_removed PROPERTIES
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{[^}]*},{[^}]*},{[^}]*}\\],"
  FAIL_REGULAR_EXPRESSION "\"break\"")
add_test(NAME cli.edit_rejects_break_word
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "break 1 line")
set_tests_properties(cli.edit_rejects_break_word PROPERTIES
  PASS_REGULAR_EXPRESSION "break: auto, system, page or keep, not line")
add_test(NAME cli.edit_rejects_break_measure
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "break 2 system")
set_tests_properties(cli.edit_rejects_break_measure PROPERTIES
  PASS_REGULAR_EXPRESSION "break: no measure 2")
# A measure's spacing (ADR-0152): the song's on its measures, a track's own on
# the track, and "none" back to 100 percent; the file keeps them.
set(ELARA_CLI_SPACING "${CMAKE_CURRENT_BINARY_DIR}/cli-spacing.elara")
add_test(NAME cli.edit_measure_spacing
  COMMAND elara-cli --json edit --out "${ELARA_CLI_SPACING}" "add-track electric-guitar"
    "append-measures 4" "measure-spacing 1 150" "measure-spacing 2 60 track 0"
    "measure-spacing 3 200" "measure-spacing 3 none")
set_tests_properties(cli.edit_measure_spacing PROPERTIES
  FIXTURES_SETUP cli_spacing
  PASS_REGULAR_EXPRESSION "\"notes\":0,\"spacing\":\\[{\"measure\":2,\"spacing\":60}\\]}\\],.*\"measures\":\\[{[^}]*},{[^}]*\"spacing\":150},{[^}]*},{[^}]*}\\],.*\"undo\":{\"count\":6,\"next\":\"Change measure spacing\"}"
  FAIL_REGULAR_EXPRESSION "\"spacing\":200")
add_test(NAME cli.dump_measure_spacing COMMAND elara-cli --json dump "${ELARA_CLI_SPACING}")
set_tests_properties(cli.dump_measure_spacing PROPERTIES
  FIXTURES_REQUIRED cli_spacing
  PASS_REGULAR_EXPRESSION "\"layout\":\\[{\"measure\":1,\"spacing\":150}\\],\"tracks\":\\[.*\"layout\":\\[{\"measure\":2,\"spacing\":60}\\]")
add_test(NAME cli.edit_rejects_measure_spacing
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "measure-spacing 1 300")
set_tests_properties(cli.edit_rejects_measure_spacing PROPERTIES
  PASS_REGULAR_EXPRESSION "measure-spacing: 50 to 200 percent, not 300")
# Clearing the layout adjustments of a range (ADR-0152), which edit counts:
# room before a beat of measure 0, the track's spacing of measure 1 and its
# break at 2; measure 3 keeps its spacing, outside the range.
add_test(NAME cli.edit_reset_layout
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 4"
    "caret 0 0 0 5" "fret 2" "room 1" "measure-spacing 1 150 track 0"
    "measure-spacing 3 80 track 0" "break 2 system track 0" "reset-layout 0 2 all track 0")
set_tests_properties(cli.edit_reset_layout PROPERTIES
  PASS_REGULAR_EXPRESSION "\"spacing\":\\[{\"measure\":3,\"spacing\":80}\\]}\\],.*\"next\":\"Clear layout adjustments\"},.*\"cleared\":{\"room\":1,\"spacing\":1,\"breaks\":1}"
  FAIL_REGULAR_EXPRESSION "\"breaks\":\\[")
add_test(NAME cli.edit_reset_layout_text
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 4"
    "break 2 page" "reset-layout 0 3 breaks")
set_tests_properties(cli.edit_reset_layout_text PROPERTIES
  PASS_REGULAR_EXPRESSION "cleared: room before 0 beat\\(s\\), the spacing of 0 measure\\(s\\), 1 break\\(s\\)")
add_test(NAME cli.edit_rejects_reset_layout
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 2" "reset-layout 0 1 notes")
set_tests_properties(cli.edit_rejects_reset_layout PROPERTIES
  PASS_REGULAR_EXPRESSION "reset-layout: room, spacing, breaks or all, not notes")
# Looser measures take fewer to a system: of 16 empty measures the first
# system holds 11, and 10 once the first four are at 200 percent in the
# track's layouts, which a track shown alone reads.
set(ELARA_CLI_LOOSE "${CMAKE_CURRENT_BINARY_DIR}/cli-loose.elara")
add_test(NAME cli.edit_loose_measures
  COMMAND elara-cli --json edit --out "${ELARA_CLI_LOOSE}" "add-track electric-guitar"
    "append-measures 16" "measure-spacing 0 200 track 0" "measure-spacing 1 200 track 0"
    "measure-spacing 2 200 track 0" "measure-spacing 3 200 track 0")
set_tests_properties(cli.edit_loose_measures PROPERTIES FIXTURES_SETUP cli_loose)
add_test(NAME cli.render_measure_spacing
  COMMAND elara-cli --json render "${ELARA_CLI_LOOSE}" --track 0 --layout page)
set_tests_properties(cli.render_measure_spacing PROPERTIES
  FIXTURES_REQUIRED cli_loose
  PASS_REGULAR_EXPRESSION "\"systems\":\\[{\"firstMeasure\":0,\"measureCount\":10,")
# The marks an editor shows where the layout is adjusted (ADR-0152): room
# before measure 0's first beat, the track's spacing of measure 1 and its
# system break at measure 3, which the track shown alone reads.
set(ELARA_CLI_MARKS "${CMAKE_CURRENT_BINARY_DIR}/cli-marks.elara")
add_test(NAME cli.edit_layout_marks
  COMMAND elara-cli edit --out "${ELARA_CLI_MARKS}" "add-track electric-guitar"
    "append-measures 6" "caret 0 0 0 5" "fret 2" "room 1" "measure-spacing 1 150 track 0"
    "break 3 system track 0")
set_tests_properties(cli.edit_layout_marks PROPERTIES FIXTURES_SETUP cli_marks)
add_test(NAME cli.render_marks
  COMMAND elara-cli --json render "${ELARA_CLI_MARKS}" --track 0 --layout page --marks)
set_tests_properties(cli.render_marks PROPERTIES
  FIXTURES_REQUIRED cli_marks
  PASS_REGULAR_EXPRESSION "\"marks\":\\[{\"kind\":\"room\",\"page\":0,\"measure\":0,\"x\":[0-9.]+,\"y\":[0-9.]+,\"value\":4},{\"kind\":\"spacing\",\"page\":0,\"measure\":1,[^}]*,\"value\":150},{\"kind\":\"systemBreak\",\"page\":0,\"measure\":3,[^}]*,\"value\":0}\\]")
add_test(NAME cli.render_marks_text
  COMMAND elara-cli render "${ELARA_CLI_MARKS}" --track 0 --layout page --marks)
set_tests_properties(cli.render_marks_text PROPERTIES
  FIXTURES_REQUIRED cli_marks
  PASS_REGULAR_EXPRESSION "mark: room at measure 1 on page 1, x [0-9.]+, y [0-9.]+ \\(4\\)[\r\n]+mark: spacing at measure 2 on page 1, x [0-9.]+, y [0-9.]+ \\(150\\)[\r\n]+mark: systemBreak at measure 4 on page 1")
add_test(NAME cli.render_no_marks
  COMMAND elara-cli render "${ELARA_CORPUS}/musicxml/melody.musicxml" --layout page --marks)
set_tests_properties(cli.render_no_marks PROPERTIES PASS_REGULAR_EXPRESSION "marks: none")
# Where the short voices of the tracks shown leave a gap (ADR-0021): measure 1
# of the first track lacks three quarters, measure 0 of the second a half.
set(ELARA_CLI_GAPS "${CMAKE_CURRENT_BINARY_DIR}/cli-gaps.elara")
add_test(NAME cli.edit_gaps
  COMMAND elara-cli edit --out "${ELARA_CLI_GAPS}" "add-track electric-guitar"
    "add-track electric-guitar" "append-measures 3" "note 0 1 6 3 4" "note 1 0 6 3 2")
set_tests_properties(cli.edit_gaps PROPERTIES FIXTURES_SETUP cli_gaps)
add_test(NAME cli.render_gaps
  COMMAND elara-cli --json render "${ELARA_CLI_GAPS}" --track 0 --layout page --gaps)
set_tests_properties(cli.render_gaps PROPERTIES
  FIXTURES_REQUIRED cli_gaps
  PASS_REGULAR_EXPRESSION "\"gaps\":\\[{\"page\":0,\"track\":0,\"staff\":0,\"measure\":1,\"voice\":0,\"x\":[0-9.]+,\"y\":[0-9.]+,\"width\":[0-9.]+,\"height\":[0-9.]+}\\]")
add_test(NAME cli.render_gaps_text
  COMMAND elara-cli render "${ELARA_CLI_GAPS}" --tracks all --layout page --gaps)
set_tests_properties(cli.render_gaps_text PROPERTIES
  FIXTURES_REQUIRED cli_gaps
  PASS_REGULAR_EXPRESSION "gap: measure 2, track 1, staff 1, voice 1 on page 1, x [0-9.]+, y [0-9.]+, width [0-9.]+, height [0-9.]+[\r\n]+gap: measure 1, track 2, staff 1, voice 1 on page 1")
add_test(NAME cli.render_no_gaps
  COMMAND elara-cli render "${ELARA_CORPUS}/musicxml/melody.musicxml" --layout page --gaps)
set_tests_properties(cli.render_no_gaps PROPERTIES PASS_REGULAR_EXPRESSION "gaps: none")
# The page layout keeps them: the second track alone reads its own, a page
# break at measure 5 and measure 4 kept with the one before.
add_test(NAME cli.render_breaks
  COMMAND elara-cli --json render "${ELARA_CLI_BREAKS}" --track 1 --layout page)
set_tests_properties(cli.render_breaks PROPERTIES
  FIXTURES_REQUIRED cli_breaks
  PASS_REGULAR_EXPRESSION "\"systems\":\\[{\"firstMeasure\":0,\"measureCount\":5,.*\"systems\":\\[{\"firstMeasure\":5,\"measureCount\":2,")
# Measures per system win over stored breaks, and the kept measure that starts
# a system is reported.
add_test(NAME cli.render_issues_keep_broken
  COMMAND elara-cli --json render "${ELARA_CLI_BREAKS}" --track 1 --layout page
          --measures-per-system 2 --issues)
set_tests_properties(cli.render_issues_keep_broken PROPERTIES
  FIXTURES_REQUIRED cli_breaks
  PASS_REGULAR_EXPRESSION "\"issues\":\\[{\"kind\":\"keepBroken\",\"page\":0,\"measure\":4,\"roles\":\\[\\],")
add_test(NAME cli.render_issues_keep_broken_text
  COMMAND elara-cli render "${ELARA_CLI_BREAKS}" --track 1 --layout page
          --measures-per-system 2 --issues)
set_tests_properties(cli.render_issues_keep_broken_text PROPERTIES
  FIXTURES_REQUIRED cli_breaks
  PASS_REGULAR_EXPRESSION "issue: measure 5 on page 1 starts a system, though kept with the one before")
# Locking (ADR-0152) keeps each system where it is as breaks: a system break at
# its first measure, a keep at the others, measure 0 left alone; one undo step.
# A fret entered afterwards fits, and the systems stay where they were.
set(ELARA_CLI_LOCKED "${CMAKE_CURRENT_BINARY_DIR}/cli-locked.elara")
add_test(NAME cli.edit_lock_breaks
  COMMAND elara-cli --json edit --out "${ELARA_CLI_LOCKED}" "add-track electric-guitar"
    "append-measures 23" "lock-breaks" "caret 0 9 0 5" "fret 3")
set_tests_properties(cli.edit_lock_breaks PROPERTIES
  FIXTURES_SETUP cli_locked
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{[^}]*},{[^}]*\"break\":\"keep\"},.*\"break\":\"system\"}.*\"undo\":{\"count\":4,\"next\":\"Enter note\"}"
  FAIL_REGULAR_EXPRESSION "\"measures\":\\[{[^}]*\"break\"")
add_test(NAME cli.render_locked
  COMMAND elara-cli --json render "${ELARA_CLI_LOCKED}" --layout page --issues)
set_tests_properties(cli.render_locked PROPERTIES
  FIXTURES_REQUIRED cli_locked
  PASS_REGULAR_EXPRESSION "\"issues\":\\[\\]"
  FAIL_REGULAR_EXPRESSION "keepBroken")
add_test(NAME cli.edit_lock_breaks_undo
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 7" "lock-breaks"
    undo)
set_tests_properties(cli.edit_lock_breaks_undo PROPERTIES
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":2,\"next\":\"Insert measures\"}"
  FAIL_REGULAR_EXPRESSION "\"break\"")
# A range of a track: the track's own breaks, measures 2 to 5 only.
add_test(NAME cli.edit_lock_breaks_track
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 7"
    "lock-breaks 2 5 track 0")
set_tests_properties(cli.edit_lock_breaks_track PROPERTIES
  PASS_REGULAR_EXPRESSION "\"breaks\":\\[{\"measure\":2,\"break\":\"[a-z]+\"},{\"measure\":3,\"break\":\"[a-z]+\"},{\"measure\":4,\"break\":\"[a-z]+\"},{\"measure\":5,\"break\":\"[a-z]+\"}\\]}")
# Unlocking takes system breaks and keeps back to auto; a page break stays.
add_test(NAME cli.edit_unlock_breaks
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 7" "lock-breaks"
    "break 3 page" "unlock-breaks")
set_tests_properties(cli.edit_unlock_breaks PROPERTIES
  PASS_REGULAR_EXPRESSION "\"measures\":\\[{[^}]*},{[^}]*},{[^}]*},{[^}]*\"break\":\"page\"}.*\"next\":\"Unlock system breaks\"}"
  FAIL_REGULAR_EXPRESSION "\"break\":\"(system|keep)\"")
add_test(NAME cli.edit_rejects_lock_range
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 3" "lock-breaks 2 9")
set_tests_properties(cli.edit_rejects_lock_range PROPERTIES
  PASS_REGULAR_EXPRESSION "lock-breaks: no measures 2 to 9")
add_test(NAME cli.edit_rejects_lock_word
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 3"
    "unlock-breaks 1 2 tracks 0")
set_tests_properties(cli.edit_rejects_lock_word PROPERTIES
  PASS_REGULAR_EXPRESSION "unlock-breaks: expected track: tracks")

# The clarinet of band.gp gets louder halfway through measure 2 (ADR-0191).
add_test(NAME cli.sequence_lists_mix_points
  COMMAND elara-cli --json sequence "${ELARA_CORPUS}/gp/band.gp")
set_tests_properties(cli.sequence_lists_mix_points PROPERTIES
  PASS_REGULAR_EXPRESSION "\"mixPoints\":\\[{\"track\":3,\"parameter\":\"volume\",\"time\":[0-9.]+,\"value\":0.8}\\]}")

# Layout settings (ADR-0153): the song's paper, staff space and margin lay out
# its pages; render's own options win over them.
set(ELARA_CLI_SETTINGS "${CMAKE_CURRENT_BINARY_DIR}/cli-settings.elara")
add_test(NAME cli.edit_layout_settings
  COMMAND elara-cli --json edit --out "${ELARA_CLI_SETTINGS}" "add-track electric-guitar"
    "append-measures 8" "layout-settings paper letter" "layout-settings staff-space 2"
    "layout-settings margin 20" "layout-settings density 120" "layout-settings density 120")
set_tests_properties(cli.edit_layout_settings PROPERTIES
  FIXTURES_SETUP cli_settings
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":6,\"next\":\"Change layout settings\"}")
add_test(NAME cli.render_layout_settings
  COMMAND elara-cli --json render --layout page "${ELARA_CLI_SETTINGS}")
set_tests_properties(cli.render_layout_settings PROPERTIES
  FIXTURES_REQUIRED cli_settings
  PASS_REGULAR_EXPRESSION "\"pages\":\\[{\"width\":107\\.95,\"top\":0,\"bottom\":139\\.7,.*\"systems\":\\[{\"firstMeasure\":0,\"measureCount\":[0-9]+,\"x\":10,")
add_test(NAME cli.render_options_over_settings
  COMMAND elara-cli --json render --layout page --staff-space 1.75 --paper a4
    "${ELARA_CLI_SETTINGS}")
set_tests_properties(cli.render_options_over_settings PROPERTIES
  FIXTURES_REQUIRED cli_settings
  PASS_REGULAR_EXPRESSION "\"pages\":\\[{\"width\":120,\"top\":0,\"bottom\":169\\.71[0-9]*,.*\"systems\":\\[{\"firstMeasure\":0,\"measureCount\":[0-9]+,\"x\":11\\.428")
add_test(NAME cli.dump_layout_settings COMMAND elara-cli --json dump "${ELARA_CLI_SETTINGS}")
set_tests_properties(cli.dump_layout_settings PROPERTIES
  FIXTURES_REQUIRED cli_settings
  PASS_REGULAR_EXPRESSION "\"layoutSettings\":{\"paperWidth\":215\\.9,\"paperHeight\":279\\.4,\"staffSpace\":2,\"margin\":20,\"density\":120},\"measures\"")
add_test(NAME cli.edit_rejects_layout_setting
  COMMAND elara-cli edit "layout-settings colour blue")
set_tests_properties(cli.edit_rejects_layout_setting PROPERTIES
  PASS_REGULAR_EXPRESSION "layout-settings: paper, staff-space, margin, density, staff-distance, staff-gap, system-distance, system-gap or last-system-fill, not colour")
add_test(NAME cli.edit_rejects_layout_density
  COMMAND elara-cli edit "layout-settings density 200")
set_tests_properties(cli.edit_rejects_layout_density PROPERTIES
  PASS_REGULAR_EXPRESSION "the density must be from 70 to 150, not 200")
add_test(NAME cli.edit_rejects_layout_paper
  COMMAND elara-cli edit "layout-settings paper 210by297")
set_tests_properties(cli.edit_rejects_layout_paper PROPERTIES
  PASS_REGULAR_EXPRESSION "paper is a4, letter or <width>x<height>, not 210by297")

# Room before a beat (ADR-0152): set at the caret, saved in staff spaces, and
# the column of that beat further right.
set(ELARA_CLI_ROOM "${CMAKE_CURRENT_BINARY_DIR}/cli-room.elara")
add_test(NAME cli.edit_room
  COMMAND elara-cli --json edit --out "${ELARA_CLI_ROOM}" "add-track electric-guitar"
    "append-measures 1" "caret 0 0 0 5" "fret 2" right "fret 3" right "fret 5" "room 4"
    "room 1.5")
set_tests_properties(cli.edit_room PROPERTIES
  FIXTURES_SETUP cli_room
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Set room\"}")
add_test(NAME cli.dump_room COMMAND elara-cli --json dump "${ELARA_CLI_ROOM}")
set_tests_properties(cli.dump_room PROPERTIES
  FIXTURES_REQUIRED cli_room
  PASS_REGULAR_EXPRESSION "{\"duration\":\"4\",\"room\":1\\.5,\"notes\"")
add_test(NAME cli.edit_room_none
  COMMAND elara-cli --json edit "add-track electric-guitar" "append-measures 1"
    "caret 0 0 0 5" "fret 2" "room -0.5" "room none")
set_tests_properties(cli.edit_room_none PROPERTIES
  PASS_REGULAR_EXPRESSION "\"undo\":{\"count\":[0-9]+,\"next\":\"Remove room\"}")
add_test(NAME cli.edit_rejects_room
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "caret 0 0 0 5"
    "fret 2" "room 1.3")
set_tests_properties(cli.edit_rejects_room PROPERTIES
  PASS_REGULAR_EXPRESSION "room: a multiple of 0.25 from -2 to 10, or none, not 1.3")
add_test(NAME cli.edit_rejects_wide_room
  COMMAND elara-cli edit "add-track electric-guitar" "append-measures 1" "caret 0 0 0 5"
    "fret 2" "room 10.25")
set_tests_properties(cli.edit_rejects_wide_room PROPERTIES
  PASS_REGULAR_EXPRESSION "room: a multiple of 0.25 from -2 to 10, or none, not 10.25")
