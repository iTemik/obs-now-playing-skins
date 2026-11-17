# Windows: "package" target builds release/<name>-<version>-windows-x64.zip
#   obs-plugins/64bit/obs-vk-music.dll
#   data/obs-plugins/obs-vk-music/...
#   obs-vk-music-INSTALL.txt
# The archive mirrors the OBS install folder: extract it into C:\Program Files\obs-studio.

include_guard(GLOBAL)

# CMAKE_INSTALL_PREFIX comes from %ALLUSERSPROFILE% with backslashes; CPack writes it into
# CPackConfig.cmake unescaped ("Invalid character escape '\\P'"), so normalize it.
string(REPLACE "\\" "/" CPACK_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

set(CPACK_GENERATOR ZIP)
set(CPACK_PACKAGE_NAME "${CMAKE_PROJECT_NAME}")
set(CPACK_PACKAGE_VERSION "${CMAKE_PROJECT_VERSION}")
set(CPACK_PACKAGE_FILE_NAME "${CMAKE_PROJECT_NAME}-${CMAKE_PROJECT_VERSION}-windows-x64")
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)
set(CPACK_OUTPUT_FILE_PREFIX "${CMAKE_CURRENT_SOURCE_DIR}/release")
set(CPACK_VKM_INSTALL_DOC "${CMAKE_CURRENT_SOURCE_DIR}/packaging/INSTALL.txt")
set(CPACK_PRE_BUILD_SCRIPTS "${CMAKE_CURRENT_SOURCE_DIR}/packaging/add-install-doc.cmake")

include(CPack)
