# Strict warnings for Ghostnote's own code, and the sanitizers GHOSTNOTE_SANITIZE lists
# (ADR-0105).
#
# Third-party code (JUCE module sources compiled into ghostnote_audio_juce, Qt's
# generated moc/qmlcache files) must not be held to these flags, so there are
# two entry points:
#   ghostnote_target_warnings(<target>)      - every source of a target we own
#   ghostnote_source_warnings(<file>...)     - selected files of a mixed target
#   ghostnote_own_source_warnings(<target>)  - the files of a mixed target that are
#                                              in its source folder (ADR-0260)

function(_ghostnote_warning_flags out_var)
  if(MSVC)
    # /w15038: members initialized out of order, which GCC and Clang report too.
    set(flags /W4 /permissive- /w14265 /w14296 /w14826 /w14905 /w14906 /w14928 /w15038)
    if(GHOSTNOTE_WARNINGS_AS_ERRORS)
      list(APPEND flags /WX)
    endif()
  else()
    set(flags
      -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
      -Wnon-virtual-dtor -Wold-style-cast -Wcast-align -Woverloaded-virtual
      -Wnull-dereference -Wdouble-promotion -Wimplicit-fallthrough)
    if(GHOSTNOTE_WARNINGS_AS_ERRORS)
      list(APPEND flags -Werror)
      if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        # GCC finds these only when optimising (never in the dev preset), from
        # an analysis that also flags paths inside libstdc++ and loops it
        # cannot prove run: shown, but not fatal to a release build.
        list(APPEND flags -Wno-error=null-dereference -Wno-error=array-bounds
          -Wno-error=stringop-overflow -Wno-error=stringop-overread
          -Wno-error=maybe-uninitialized)
      endif()
    endif()
  endif()
  set(${out_var} ${flags} PARENT_SCOPE)
endfunction()

# Sanitizers for Ghostnote's code only: JUCE's sources and the vcpkg packages stay
# as they are. _GLIBCXX_ASSERTIONS adds bounds checks to libstdc++'s containers.
function(_ghostnote_sanitizer_flags out_var)
  set(flags)
  if(GHOSTNOTE_SANITIZE)
    set(flags -fsanitize=${GHOSTNOTE_SANITIZE} -fno-sanitize-recover=all -fno-omit-frame-pointer
      -D_GLIBCXX_ASSERTIONS)
  endif()
  set(${out_var} ${flags} PARENT_SCOPE)
endfunction()

function(ghostnote_target_warnings target)
  _ghostnote_warning_flags(flags)
  _ghostnote_sanitizer_flags(sanitizers)
  target_compile_options(${target} PRIVATE ${flags} ${sanitizers})
  if(GHOSTNOTE_SANITIZE)
    # The sanitizer runtime goes to every program that links the target.
    target_link_options(${target} PUBLIC -fsanitize=${GHOSTNOTE_SANITIZE})
  endif()
endfunction()

function(ghostnote_source_warnings)
  _ghostnote_warning_flags(flags)
  _ghostnote_sanitizer_flags(sanitizers)
  list(APPEND flags ${sanitizers})
  set_source_files_properties(${ARGN}
    DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    PROPERTIES COMPILE_OPTIONS "${flags}")
endfunction()

# The warnings for the .cpp files of <target> that are in its source folder, read
# from the target's sources: called once they are all added, it names each file
# once, where the target lists it. Files generated in the build folder (moc,
# qmlcache, resources) are left out (ADR-0260).
function(ghostnote_own_source_warnings target)
  get_target_property(sources ${target} SOURCES)
  get_target_property(folder ${target} SOURCE_DIR)
  set(own)
  foreach(source IN LISTS sources)
    if(NOT source MATCHES "\\.cpp$" OR source MATCHES "^\\$<")
      continue()
    endif()
    cmake_path(ABSOLUTE_PATH source BASE_DIRECTORY "${folder}" NORMALIZE OUTPUT_VARIABLE path)
    cmake_path(IS_PREFIX folder "${path}" NORMALIZE inside)
    if(inside AND EXISTS "${path}")
      list(APPEND own "${path}")
    endif()
  endforeach()
  if(NOT own)
    message(FATAL_ERROR "ghostnote_own_source_warnings: ${target} has no source of ours")
  endif()
  ghostnote_source_warnings(${own})
endfunction()
