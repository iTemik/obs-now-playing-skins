cmake_minimum_required(VERSION 3.28...3.30)

# Windows only for now (Windows media controls); Linux builds for the tests. macOS was removed in 0.33.0.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
  message(FATAL_ERROR "macOS is not supported: the plugin reads the Windows media controls.")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/common/bootstrap.cmake" NO_POLICY_SCOPE)

project(${_name} VERSION ${_version})

# The version lives in buildspec.json: re-run CMake when it changes, so the
# plugin version and the package name (obs-now-playing-skins-<version>-windows-x64.zip) follow it.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/buildspec.json")

option(ENABLE_FRONTEND_API "Use obs-frontend-api for UI functionality" ON)
option(ENABLE_QT "Use Qt functionality" ON)

include(compilerconfig)
include(defaults)
include(helpers)

add_library(${CMAKE_PROJECT_NAME} MODULE)

find_package(libobs REQUIRED)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::libobs)

if(ENABLE_FRONTEND_API)
  find_package(obs-frontend-api REQUIRED)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::obs-frontend-api)
endif()

if(ENABLE_QT)
  find_package(Qt6 REQUIRED COMPONENTS Widgets Core Gui)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)
  target_compile_options(
    ${CMAKE_PROJECT_NAME}
    PRIVATE $<$<C_COMPILER_ID:Clang,AppleClang>:-Wno-quoted-include-in-framework-header -Wno-comma>
  )
  set_target_properties(
    ${CMAKE_PROJECT_NAME}
    PROPERTIES AUTOMOC ON AUTOUIC ON AUTORCC ON
  )
endif()

# src/core: OBS-independent logic, also built by the unit tests (tests/CMakeLists.txt).
set(
  NOWPLAYING_CORE_SOURCES
  src/core/audio-viz.cpp
  src/core/http-server.cpp
  src/core/json.cpp
  src/core/media-util.cpp
  src/core/overlay-url.cpp
  src/core/scene-light.cpp
  src/core/skins.cpp
  src/core/state.cpp
)
target_sources(
  ${CMAKE_PROJECT_NAME}
  PRIVATE
    ${NOWPLAYING_CORE_SOURCES}
    src/dock.cpp
    src/overlay-source.cpp
    src/plugin-main.cpp
    src/scene-sampler.cpp
    src/server.cpp
    src/settings.cpp
    src/smtc.cpp
    src/palette-icons.cpp
)
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_include_directories(${CMAKE_PROJECT_NAME} SYSTEM PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/deps/httplib")
if(WIN32)
  target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE _WIN32_WINNT=0x0A00)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE ws2_32 windowsapp)
  # C++/WinRT (src/smtc.cpp, Windows media sessions) needs C++20.
  set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES CXX_STANDARD 20)
endif()

set_target_properties_plugin(${CMAKE_PROJECT_NAME} PROPERTIES OUTPUT_NAME ${_name})

# OBS reads the version it shows in Tools > Plugin Manager from data/manifest.json.
configure_file(cmake/manifest.json.in "${CMAKE_CURRENT_BINARY_DIR}/manifest.json" @ONLY)
target_add_resource(${CMAKE_PROJECT_NAME} "${CMAKE_CURRENT_BINARY_DIR}/manifest.json")

if(WIN32)
  include(cmake/windows/package.cmake)
endif()

# Unit tests for src/core (tests/), part of this project so that IDEs find them: VS Code CMake Tools
# shows them in Testing, Visual Studio in Test Explorer; on the command line `ctest --preset <preset>`.
# -DENABLE_TESTS=OFF leaves them out. tests/ also builds on its own: cmake -S tests -B build-tests.
option(ENABLE_TESTS "Build the unit tests (tests/)" ON)
if(ENABLE_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
