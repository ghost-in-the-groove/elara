# SPDX-License-Identifier: AGPL-3.0-or-later
#
# A standalone benchmark of Neural Amp Modeler captures; not part of Ghostnote's
# build (see README.md). Windows and MSVC only, like the measurements.

cmake_minimum_required(VERSION 3.25)
project(nam_bench LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)

# Pinned sources. SOURCE_SUBDIR names a folder without a CMakeLists.txt, so
# the sources are only downloaded; this file compiles what it needs.
set(NAM_CORE_COMMIT d3189ed482ded880c128bf312941266c4fa5ceec) # 2026-11-10, after v0.6.0
set(EIGEN_COMMIT bc3b39870ecb690a623a3f49149a358b95c5781d)    # NeuralAmpModelerCore's submodule
FetchContent_Declare(nam_core
  URL https://github.com/sdatkinson/NeuralAmpModelerCore/archive/${NAM_CORE_COMMIT}.tar.gz
  URL_HASH SHA256=6a77603c5b65db709fd8ece1b7b694cf0dc24049f4969d60a07a9278e9ffa915
  SOURCE_SUBDIR none)
FetchContent_Declare(eigen
  URL https://gitlab.com/libeigen/eigen/-/archive/${EIGEN_COMMIT}/eigen-${EIGEN_COMMIT}.tar.gz
  URL_HASH SHA256=5f6557d1aca6e959a4b955c55f2935261fd30de59c0c79e35bc6d5cbe1de22d1
  SOURCE_SUBDIR none)
FetchContent_Declare(r8brain
  URL https://github.com/avaneev/r8brain-free-src/archive/refs/tags/version-6.5.tar.gz
  URL_HASH SHA256=09114b9e6dc6ccee3049534bbb94a7d40a8a07fdfe86e4edce03f76078cee45d
  SOURCE_SUBDIR none)
FetchContent_MakeAvailable(nam_core eigen r8brain)

file(GLOB NAM_SOURCES "${nam_core_SOURCE_DIR}/NAM/*.cpp" "${nam_core_SOURCE_DIR}/NAM/*/*.cpp")

option(NAM_BENCH_AVX2 "Build with /arch:AVX2 (Ghostnote's own build does not)" OFF)

# nam_bench times; nam_bench_heap links the debug C runtime so that every
# allocation reaches a hook, to count the memory a model holds and any
# allocation while it plays. Both are optimised alike.
foreach(target nam_bench nam_bench_heap)
  add_executable(${target} nam_bench.cpp ${NAM_SOURCES} "${r8brain_SOURCE_DIR}/r8bbase.cpp")
  target_include_directories(${target} PRIVATE
    "${nam_core_SOURCE_DIR}" "${nam_core_SOURCE_DIR}/NAM" "${nam_core_SOURCE_DIR}/Dependencies/nlohmann"
    "${r8brain_SOURCE_DIR}")
  target_include_directories(${target} SYSTEM PRIVATE "${eigen_SOURCE_DIR}")
  # Float samples, as Ghostnote's audio engine; the A2 fast path is on by default
  # in NeuralAmpModelerCore's own build.
  target_compile_definitions(${target} PRIVATE NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST NOMINMAX WIN32_LEAN_AND_MEAN)
  if(MSVC)
    target_compile_options(${target} PRIVATE /O2 /Ob2 /EHsc /bigobj /utf-8 /W1)
    if(NAM_BENCH_AVX2)
      target_compile_options(${target} PRIVATE /arch:AVX2)
    endif()
  endif()
endforeach()

target_compile_definitions(nam_bench_heap PRIVATE NAM_BENCH_HEAP _DEBUG _ITERATOR_DEBUG_LEVEL=0)
set_target_properties(nam_bench_heap PROPERTIES MSVC_RUNTIME_LIBRARY MultiThreadedDebugDLL)
