# elara_update: whether a newer Elara is out (ADR-0192). It says what to ask
# GitHub and reads its answers; the app does the fetching. No Qt, no JUCE
# (see README.md).
find_package(yyjson CONFIG REQUIRED)
find_package(Git QUIET)

# The commit the sources are at, read at every build into build.cpp, which is
# only rewritten when the commit changes.
set(_elara_build_cpp "${CMAKE_CURRENT_BINARY_DIR}/build.cpp")
add_custom_target(elara_build_commit
  COMMAND "${CMAKE_COMMAND}" "-DGIT=${GIT_EXECUTABLE}" "-DSOURCE_DIR=${PROJECT_SOURCE_DIR}"
    "-DTEMPLATE=${CMAKE_CURRENT_SOURCE_DIR}/src/build.cpp.in" "-DOUTPUT=${_elara_build_cpp}"
    -P "${PROJECT_SOURCE_DIR}/cmake/ElaraBuildCommit.cmake"
  BYPRODUCTS "${_elara_build_cpp}"
  COMMENT "Reading the commit the sources are at"
  VERBATIM)

add_library(elara_update STATIC
  src/check.cpp
  "${_elara_build_cpp}")
add_library(elara::update ALIAS elara_update)
add_dependencies(elara_update elara_build_commit)

target_include_directories(elara_update PUBLIC include)
target_link_libraries(elara_update
  PUBLIC elara::core
  PRIVATE yyjson::yyjson)
elara_target_warnings(elara_update)
