# Windows: "package" target builds release/<name>-<version>-windows-x64.zip
#   obs-vk-music/bin/64bit/obs-vk-music.dll
#   obs-vk-music/data/...
#   INSTALL.txt
# The archive is ready to unpack into C:\ProgramData\obs-studio\plugins\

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
