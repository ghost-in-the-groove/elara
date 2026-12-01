# ghostnote_update: whether a newer Ghostnote is out (ADR-0192). It says what to ask
# GitHub and reads its answers; the app does the fetching. No Qt, no JUCE
# (see README.md).
find_package(yyjson CONFIG REQUIRED)
find_package(Git QUIET)

# The commit the sources are at, read at every build into build.cpp, which is
# only rewritten when the commit changes.
set(_ghostnote_build_cpp "${CMAKE_CURRENT_BINARY_DIR}/build.cpp")
add_custom_target(ghostnote_build_commit
  COMMAND "${CMAKE_COMMAND}" "-DGIT=${GIT_EXECUTABLE}" "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
    "-DTEMPLATE=${CMAKE_CURRENT_SOURCE_DIR}/src/build.cpp.in" "-DOUTPUT=${_ghostnote_build_cpp}"
    -P "${PROJECT_SOURCE_DIR}/cmake/GhostnoteBuildCommit.cmake"
  BYPRODUCTS "${_ghostnote_build_cpp}"
  COMMENT "Reading the commit the sources are at"
  VERBATIM)

add_library(ghostnote_update STATIC
  src/check.cpp
  "${_ghostnote_build_cpp}")
add_library(ghostnote::update ALIAS ghostnote_update)
add_dependencies(ghostnote_update ghostnote_build_commit)

target_include_directories(ghostnote_update PUBLIC include)
target_link_libraries(ghostnote_update
  PUBLIC ghostnote::core
  PRIVATE yyjson::yyjson)
ghostnote_target_warnings(ghostnote_update)
