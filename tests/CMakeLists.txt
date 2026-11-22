# Unit and integration tests for src/core. Standalone: needs only a C++17 compiler and CMake,
# not OBS, Qt or the Windows SDK.
#
#   cmake -S tests -B build-tests
#   cmake --build build-tests
#   ctest --test-dir build-tests --output-on-failure
#
# -DVKM_SANITIZE=ON adds AddressSanitizer + UndefinedBehaviorSanitizer (GCC/Clang).
cmake_minimum_required(VERSION 3.16)
project(obs-now-playing-skins-tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(VKM_SANITIZE "Build tests with ASan + UBSan" OFF)

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
add_library(
  vkm_core
  STATIC
  ${ROOT}/src/core/audio-viz.cpp
  ${ROOT}/src/core/http-server.cpp
  ${ROOT}/src/core/json.cpp
  ${ROOT}/src/core/media-util.cpp
  ${ROOT}/src/core/overlay-url.cpp
  ${ROOT}/src/core/skins.cpp
  ${ROOT}/src/core/state.cpp
)
target_include_directories(vkm_core PUBLIC "${ROOT}/src")
target_include_directories(vkm_core SYSTEM PUBLIC "${ROOT}/deps/httplib")
find_package(Threads REQUIRED)
target_link_libraries(vkm_core PUBLIC Threads::Threads)
if(WIN32)
  target_compile_definitions(vkm_core PUBLIC _WIN32_WINNT=0x0A00)
  target_link_libraries(vkm_core PUBLIC ws2_32)
endif()

if(MSVC)
  target_compile_options(vkm_core PUBLIC /W3 /WX /utf-8)
else()
  target_compile_options(vkm_core PUBLIC -Wall -Wextra -Werror)
  if(VKM_SANITIZE)
    target_compile_options(vkm_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    target_link_options(vkm_core PUBLIC -fsanitize=address,undefined)
  endif()
endif()

enable_testing()
foreach(name json media_util overlay_url skins state http_server audio_viz)
  add_executable(test_${name} test_${name}.cpp)
  target_link_libraries(test_${name} PRIVATE vkm_core)
  add_test(NAME ${name} COMMAND test_${name})
endforeach()

# Overlay page (data/web/overlay.html): Node's built-in test runner, no npm packages.
find_program(NODE_EXECUTABLE node)
if(NODE_EXECUTABLE)
  add_test(NAME overlay_page COMMAND ${NODE_EXECUTABLE} --test "${CMAKE_CURRENT_SOURCE_DIR}/web/overlay.test.mjs")
endif()
