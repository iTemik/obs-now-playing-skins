# SPDX-License-Identifier: GPL-2.0-or-later
# Windows: "package" target builds two archives and an installer in release/:
#
#   <name>-<version>-windows-x64.zip  (OBS 33 and newer; the layout OBS recommends now)
#     obs-now-playing-skins/obs-now-playing-skins.dll
#     obs-now-playing-skins/data/...
#     obs-now-playing-skins-INSTALL.txt, obs-now-playing-skins-INSTALL-ru.txt
#   Extract into C:\ProgramData\obs-studio\plugins (portable OBS: <OBS folder>\plugins).
#
#   <name>-<version>-windows-x64-legacy.zip  (OBS 30-32; OBS 33 loads it too but marks it "Legacy")
#     obs-plugins/64bit/obs-now-playing-skins.dll
#     data/obs-plugins/obs-now-playing-skins/...
#     obs-now-playing-skins-INSTALL.txt, obs-now-playing-skins-INSTALL-ru.txt
#   Extract into C:\Program Files\obs-studio.
#
#   <name>-<version>-windows-x64-setup.exe  (only if Inno Setup 6 is installed; packaging/installer.iss)
#     The files of the first archive, installed into ProgramData for OBS 30 and newer.
#
# CPack builds the legacy archive from the install rules (cmake/windows/helpers.cmake);
# packaging/make-packages.cmake runs on the staged files first and also writes the new-layout archive
# and the installer.

include_guard(GLOBAL)

# CMAKE_INSTALL_PREFIX comes from %ALLUSERSPROFILE% with backslashes; CPack writes it into
# CPackConfig.cmake unescaped ("Invalid character escape '\\P'"), so normalize it.
string(REPLACE "\\" "/" CPACK_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME "${CMAKE_PROJECT_NAME}")
set(CPACK_PACKAGE_VERSION "${CMAKE_PROJECT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME "${CMAKE_PROJECT_NAME}-${CMAKE_PROJECT_VERSION}-windows-x64-legacy")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
set(CPACK_OUTPUT_FILE_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/release")
set(CPACK_NOWPLAYING_PLUGIN "${CMAKE_PROJECT_NAME}")
set(CPACK_NOWPLAYING_PACKAGING "${CMAKE_CURRENT_SOURCE_DIR}/packaging")
set(CPACK_NOWPLAYING_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_NOWPLAYING_NOTICES "${CMAKE_CURRENT_SOURCE_DIR}/THIRD-PARTY-NOTICES.md")
set(CPACK_NOWPLAYING_HTTPLIB_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/deps/httplib/LICENSE")
set(
  CPACK_NOWPLAYING_MODERN_ZIP
  "${CMAKE_CURRENT_SOURCE_DIR}/release/${CMAKE_PROJECT_NAME}-${CMAKE_PROJECT_VERSION}-windows-x64.zip"
)
set(
  CPACK_NOWPLAYING_INSTALLER
  "${CMAKE_CURRENT_SOURCE_DIR}/release/${CMAKE_PROJECT_NAME}-${CMAKE_PROJECT_VERSION}-windows-x64-setup.exe"
)
set(CPACK_PRE_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/make-packages.cmake")

include(CPack)
