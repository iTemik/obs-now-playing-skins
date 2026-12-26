# Unit and integration tests for src/core. The plugin project (../CMakeLists.txt) includes this
# folder, so its presets build and run the tests too (ctest --preset windows-x64). It also builds
# standalone, needing only a C++17 compiler and CMake, not OBS, Qt or the Windows SDK:
#
#   cmake -S tests -B build-tests
#   cmake --build build-tests
#   ctest --test-dir build-tests --output-on-failure
#
# -DNOWPLAYING_SANITIZE=ON adds AddressSanitizer + UndefinedBehaviorSanitizer (GCC/Clang).
cmake_minimum_required(VERSION 3.16)
project(obs-now-playing-skins-tests LANGUAGES CXX)

# Standalone single-config builds default to an optimized build, like the plugin presets.
get_property(_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND NOT _multi_config AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(NOWPLAYING_SANITIZE "Build tests with ASan + UBSan" OFF)

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
add_library(
  nowplaying_core
  STATIC
  ${ROOT}/src/core/audio-viz.cpp
  ${ROOT}/src/core/http-server.cpp
  ${ROOT}/src/core/json.cpp
  ${ROOT}/src/core/media-util.cpp
  ${ROOT}/src/core/overlay-url.cpp
  ${ROOT}/src/core/scene-light.cpp
  ${ROOT}/src/core/skins.cpp
  ${ROOT}/src/core/state.cpp
)
target_include_directories(nowplaying_core PUBLIC "${ROOT}/src")
# tests/repo-skins.hpp reads the built-in skins of this repository
target_compile_definitions(nowplaying_core PUBLIC NOWPLAYING_SOURCE_DIR="${ROOT}")
target_include_directories(nowplaying_core SYSTEM PUBLIC "${ROOT}/deps/httplib")
find_package(Threads REQUIRED)
target_link_libraries(nowplaying_core PUBLIC Threads::Threads)
if(WIN32)
  target_compile_definitions(nowplaying_core PUBLIC _WIN32_WINNT=0x0A00)
  target_link_libraries(nowplaying_core PUBLIC ws2_32)
endif()

if(MSVC)
  target_compile_options(nowplaying_core PUBLIC /W3 /WX /utf-8)
else()
  target_compile_options(nowplaying_core PUBLIC -Wall -Wextra -Werror)
  if(NOWPLAYING_SANITIZE)
    target_compile_options(
      nowplaying_core
      PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all
    )
    target_link_options(nowplaying_core PUBLIC -fsanitize=address,undefined)
  endif()
endif()

enable_testing()
# Debug and sanitizer builds are many times slower: test_perf allows them more time.
target_compile_definitions(
  nowplaying_core
  PUBLIC $<$<OR:$<CONFIG:Debug>,$<CONFIG:>,$<BOOL:${NOWPLAYING_SANITIZE}>>:NOWPLAYING_SLOW_BUILD>
)

# alloc-count.cpp counts heap blocks in each test program, so every test also checks for leaks.
foreach(
  name
  json
  media_util
  overlay_url
  scene_light
  skins
  state
  http_server
  audio_viz
  perf
)
  add_executable(test_${name} test_${name}.cpp alloc-count.cpp)
  target_link_libraries(test_${name} PRIVATE nowplaying_core)
  add_test(NAME ${name} COMMAND test_${name})
endforeach()
set_tests_properties(perf PROPERTIES RUN_SERIAL TRUE)

# Overlay page (data/web/): Node's built-in test runner, no npm packages.
find_program(NODE_EXECUTABLE node)
if(NODE_EXECUTABLE)
  add_test(NAME overlay_page COMMAND ${NODE_EXECUTABLE} --test "${CMAKE_CURRENT_SOURCE_DIR}/web/overlay.test.mjs")
  # .github/scripts/version.mjs: version numbers and the changelog
  add_test(NAME version_script COMMAND ${NODE_EXECUTABLE} --test "${CMAKE_CURRENT_SOURCE_DIR}/version.test.mjs")
endif()
