# Runs inside CPack after the files are staged in the legacy layout
# (obs-plugins/64bit/<plugin>.dll, data/obs-plugins/<plugin>/...), before the legacy archive is zipped.
#  1. Writes the new-layout archive (OBS 33+): <plugin>/<plugin>.dll, <plugin>/data/..., install guide.
#  2. Puts the legacy install guide at the root of the legacy archive.
# The guides are named obs-vk-music-INSTALL.txt so they are recognizable after extracting.

set(_stage "${CPACK_TEMPORARY_INSTALL_DIRECTORY}")
set(_plugin "${CPACK_VKM_PLUGIN}")
set(_dll "${_stage}/obs-plugins/64bit/${_plugin}.dll")
set(_data "${_stage}/data/obs-plugins/${_plugin}")
if(NOT EXISTS "${_dll}" OR NOT IS_DIRECTORY "${_data}")
  message(FATAL_ERROR "make-packages: staged files not found in ${_stage}")
endif()

set(_modern "${_stage}/../vkm-modern")
file(REMOVE_RECURSE "${_modern}")
file(MAKE_DIRECTORY "${_modern}/${_plugin}")
file(COPY "${_dll}" DESTINATION "${_modern}/${_plugin}")
file(COPY "${_data}/" DESTINATION "${_modern}/${_plugin}/data")
file(COPY_FILE "${CPACK_VKM_INSTALL_DOC}" "${_modern}/obs-vk-music-INSTALL.txt")

get_filename_component(_out_dir "${CPACK_VKM_MODERN_ZIP}" DIRECTORY)
file(MAKE_DIRECTORY "${_out_dir}")
file(REMOVE "${CPACK_VKM_MODERN_ZIP}")
execute_process(
  COMMAND "${CMAKE_COMMAND}" -E tar cf "${CPACK_VKM_MODERN_ZIP}" --format=zip -- "${_plugin}" obs-vk-music-INSTALL.txt
  WORKING_DIRECTORY "${_modern}"
  RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
  message(FATAL_ERROR "make-packages: could not write ${CPACK_VKM_MODERN_ZIP}")
endif()
file(REMOVE_RECURSE "${_modern}")
message(STATUS "CPack: - package: ${CPACK_VKM_MODERN_ZIP} generated.")

file(COPY_FILE "${CPACK_VKM_INSTALL_DOC_LEGACY}" "${_stage}/obs-vk-music-INSTALL.txt")
