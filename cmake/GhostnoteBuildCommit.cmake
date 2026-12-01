# Writes OUTPUT from TEMPLATE with the commit the sources at SOURCE_DIR are at
# (ADR-0192): GHOSTNOTE_COMMIT, its 40 hexadecimal digits, and GHOSTNOTE_COMMIT_TIME,
# its time in seconds since 1970. Outside a git checkout, or without GIT, the
# commit is empty and its time 0. Run at every build (cmake -P); the file is
# only written when it changes, so an unchanged commit rebuilds nothing.
set(GHOSTNOTE_COMMIT "")
set(GHOSTNOTE_COMMIT_TIME 0)
if(GIT)
  execute_process(
    COMMAND "${GIT}" -C "${SOURCE_DIR}" log -1 "--format=%H %ct"
    OUTPUT_VARIABLE _ghostnote_commit
    RESULT_VARIABLE _ghostnote_git_result
    ERROR_QUIET
    OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(_ghostnote_git_result EQUAL 0 AND _ghostnote_commit MATCHES "^([0-9a-f]+) ([0-9]+)$")
    set(GHOSTNOTE_COMMIT "${CMAKE_MATCH_1}")
    set(GHOSTNOTE_COMMIT_TIME "${CMAKE_MATCH_2}")
  endif()
endif()
configure_file("${TEMPLATE}" "${OUTPUT}" @ONLY)
