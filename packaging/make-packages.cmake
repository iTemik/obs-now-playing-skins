# SPDX-License-Identifier: GPL-2.0-or-later
# Runs inside CPack after the files are staged in the legacy layout
# (obs-plugins/64bit/<plugin>.dll, data/obs-plugins/<plugin>/...), before the legacy archive is zipped.
#  1. Writes the new-layout archive (OBS 33+): <plugin>/<plugin>.dll, <plugin>/data/..., install guides.
#  2. Builds the installer (packaging/installer.iss) from the files of both archives, if Inno Setup 6 is installed.
#  3. Puts the install guides at the root of the legacy archive (the same guides as in 1: they cover both).
# Guides: obs-now-playing-skins-INSTALL.txt (English) and obs-now-playing-skins-INSTALL-ru.txt (Russian), named so they
# are recognizable after extracting into the OBS folder. Sources: packaging/INSTALL.{en,ru}.txt.

set(_stage "${CPACK_TEMPORARY_INSTALL_DIRECTORY}")
set(_plugin "${CPACK_NOWPLAYING_PLUGIN}")
set(_dll "${_stage}/obs-plugins/64bit/${_plugin}.dll")
set(_data "${_stage}/data/obs-plugins/${_plugin}")
if(NOT EXISTS "${_dll}" OR NOT IS_DIRECTORY "${_data}")
  message(FATAL_ERROR "make-packages: staged files not found in ${_stage}")
endif()

# License texts go into the plugin's data folder, so both archives carry them.
file(COPY_FILE "${CPACK_NOWPLAYING_LICENSE}" "${_data}/LICENSE.txt")
file(COPY_FILE "${CPACK_NOWPLAYING_NOTICES}" "${_data}/THIRD-PARTY-NOTICES.md")
file(COPY_FILE "${CPACK_NOWPLAYING_HTTPLIB_LICENSE}" "${_data}/LICENSE-cpp-httplib.txt")

set(_modern "${_stage}/../nowplaying-modern")
file(REMOVE_RECURSE "${_modern}")
file(MAKE_DIRECTORY "${_modern}/${_plugin}")
file(COPY "${_dll}" DESTINATION "${_modern}/${_plugin}")
file(COPY "${_data}/" DESTINATION "${_modern}/${_plugin}/data")
file(COPY_FILE "${CPACK_NOWPLAYING_PACKAGING}/INSTALL.en.txt" "${_modern}/obs-now-playing-skins-INSTALL.txt")
file(COPY_FILE "${CPACK_NOWPLAYING_PACKAGING}/INSTALL.ru.txt" "${_modern}/obs-now-playing-skins-INSTALL-ru.txt")

get_filename_component(_out_dir "${CPACK_NOWPLAYING_MODERN_ZIP}" DIRECTORY)
file(MAKE_DIRECTORY "${_out_dir}")
file(REMOVE "${CPACK_NOWPLAYING_MODERN_ZIP}")
execute_process(
  COMMAND
    "${CMAKE_COMMAND}" -E tar cf "${CPACK_NOWPLAYING_MODERN_ZIP}" --format=zip -- "${_plugin}"
    obs-now-playing-skins-INSTALL.txt obs-now-playing-skins-INSTALL-ru.txt
  WORKING_DIRECTORY "${_modern}"
  RESULT_VARIABLE _rc
)
if(NOT _rc EQUAL 0)
  message(FATAL_ERROR "make-packages: could not write ${CPACK_NOWPLAYING_MODERN_ZIP}")
endif()

file(REMOVE "${CPACK_NOWPLAYING_INSTALLER}")
set(_x86 "(x86)")
find_program(
  ISCC
  NAMES ISCC
  PATHS
    "$ENV{ProgramFiles${_x86}}/Inno Setup 6"
    "$ENV{ProgramFiles}/Inno Setup 6"
    "$ENV{LOCALAPPDATA}/Programs/Inno Setup 6"
)
if(ISCC)
  get_filename_component(_modern_full "${_modern}" ABSOLUTE)
  file(TO_NATIVE_PATH "${_modern_full}" _iss_modern)
  file(TO_NATIVE_PATH "${_stage}" _iss_legacy)
  file(TO_NATIVE_PATH "${_out_dir}" _iss_out)
  string(REGEX REPLACE "^.*/|\\.exe$" "" _installer_name "${CPACK_NOWPLAYING_INSTALLER}")
  execute_process(
    COMMAND
      "${ISCC}" /Qp "/DAppVersion=${CPACK_PACKAGE_VERSION}" "/DModernDir=${_iss_modern}" "/DLegacyDir=${_iss_legacy}"
      "/DOutputDir=${_iss_out}" "/DOutputName=${_installer_name}" "${CPACK_NOWPLAYING_PACKAGING}/installer.iss"
    RESULT_VARIABLE _rc
  )
  if(NOT _rc EQUAL 0)
    message(FATAL_ERROR "make-packages: could not build ${CPACK_NOWPLAYING_INSTALLER}")
  endif()
  message(STATUS "CPack: - package: ${CPACK_NOWPLAYING_INSTALLER} generated.")
else()
  message(STATUS "make-packages: Inno Setup 6 not found, the installer is not built")
endif()

file(REMOVE_RECURSE "${_modern}")
message(STATUS "CPack: - package: ${CPACK_NOWPLAYING_MODERN_ZIP} generated.")

file(COPY_FILE "${CPACK_NOWPLAYING_PACKAGING}/INSTALL.en.txt" "${_stage}/obs-now-playing-skins-INSTALL.txt")
file(COPY_FILE "${CPACK_NOWPLAYING_PACKAGING}/INSTALL.ru.txt" "${_stage}/obs-now-playing-skins-INSTALL-ru.txt")
