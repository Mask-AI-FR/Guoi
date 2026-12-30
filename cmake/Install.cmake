# cmake --install puts the app into a folder such as ~/.local:
#   bin/guoi, lib/guoi/ (libraries that came with it), share/guoi/ (icons,
#   languages, fonts, licences), share/applications/ and share/icons/ (the menu).

set(GUOI_LIBRARIES "lib/guoi")
# The old kind of search path also counts for the libraries of our libraries,
# which the new kind does not.
target_link_options(guoi PRIVATE -Wl,--disable-new-dtags)
set_target_properties(guoi PROPERTIES INSTALL_RPATH "$ORIGIN/../${GUOI_LIBRARIES}")

install(TARGETS guoi RUNTIME DESTINATION bin)
install(FILES "${GUOI_BAMBOUI_DIR}/lib/libbamboo.so" DESTINATION "${GUOI_LIBRARIES}"
    PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
install(FILES "${CMAKE_SOURCE_DIR}/LICENSE" "${CMAKE_SOURCE_DIR}/NOTICE" DESTINATION share/guoi)
install(DIRECTORY "${GUOI_BAMBOUI_DIR}/licences/" DESTINATION share/guoi/licences)

# A system update can replace ICU by one with another name, and then nothing
# built before starts any more. So the app keeps the one it was built with.
configure_file("${CMAKE_SOURCE_DIR}/cmake/InstallIcu.cmake.in" "${CMAKE_BINARY_DIR}/InstallIcu.cmake" @ONLY)
install(SCRIPT "${CMAKE_BINARY_DIR}/InstallIcu.cmake")
