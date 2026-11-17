# CMake Windows defaults module

include_guard(GLOBAL)

# Enable find_package targets to become globally available targets
set(CMAKE_FIND_PACKAGE_TARGETS_GLOBAL TRUE)

include(buildspec)

if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT)
  # Same layout as the OBS install folder (see helpers.cmake); installing there needs admin rights.
  string(REPLACE "\\" "/" _program_files "$ENV{ProgramW6432}")
  if(NOT _program_files)
    set(_program_files "C:/Program Files")
  endif()
  set(
    CMAKE_INSTALL_PREFIX
    "${_program_files}/obs-studio"
    CACHE STRING
    "Default plugin installation directory"
    FORCE
  )
endif()
