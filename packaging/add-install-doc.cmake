# Runs inside CPack after the files are staged: puts the install guide at the archive root.
# Named obs-vk-music-INSTALL.txt so it is recognizable after extracting into the OBS folder.
file(COPY_FILE "${CPACK_VKM_INSTALL_DOC}" "${CPACK_TEMPORARY_INSTALL_DIRECTORY}/obs-vk-music-INSTALL.txt")
