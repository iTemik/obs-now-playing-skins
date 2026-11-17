# Runs inside CPack after the files are staged: puts the install guide at the archive root.
file(COPY "${CPACK_VKM_INSTALL_DOC}" DESTINATION "${CPACK_TEMPORARY_INSTALL_DIRECTORY}")
