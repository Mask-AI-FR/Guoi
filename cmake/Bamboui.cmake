# bamboui draws the window. Its own build takes several minutes, so it happens
# once, while configuring, and the result is kept in GUOI_BAMBOUI_DIR.

set(GUOI_BAMBOUI_DIR "${CMAKE_BINARY_DIR}/bamboui" CACHE PATH "Built bamboui (include/, lib/ and fonts/)")
file(GLOB guoi_bamboui_patches CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/patches/bamboui/*.patch")
list(SORT guoi_bamboui_patches)
set(guoi_glfw_patch "${CMAKE_SOURCE_DIR}/cmake/glfw-see-through.patch")

# Without the ceiling, git finds the repository around the build folder, takes
# the paths for files of that one, and changes nothing at all.
function(guoi_patch folder patch)
    find_package(Git REQUIRED)
    cmake_path(GET folder PARENT_PATH above)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${above}" "${GIT_EXECUTABLE}" apply "${patch}"
        WORKING_DIRECTORY "${folder}" COMMAND_ERROR_IS_FATAL ANY)
endfunction()

# Unpacks bamboui with our patches into <work> and sets <out> to its folder.
function(guoi_unpack_bamboui out work)
    guoi_download(archive "${GUOI_BAMBOUI_URL}" "${GUOI_BAMBOUI_SHA256}" "bamboui-ed4e365.tar.gz")
    set(source "${work}/bamboui-${GUOI_BAMBOUI_COMMIT}")
    file(REMOVE_RECURSE "${source}")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${work}")
    foreach(patch IN LISTS guoi_bamboui_patches)
        guoi_patch("${source}" "${patch}")
    endforeach()
    guoi_fetch_archive(parser "${GUOI_BAMBOUI_CPP_PARSER_URL}" "${GUOI_BAMBOUI_CPP_PARSER_SHA256}" "tree-sitter-cpp-0.23.4.tar.gz")
    file(COPY "${GUOI_TREE_SITTER_DIR}/" DESTINATION "${source}/third_party/tree-sitter")
    file(COPY "${parser}/" DESTINATION "${source}/third_party/tree-sitter-cpp")
    set(${out} "${source}" PARENT_SCOPE)
endfunction()

function(guoi_build_bamboui)
    set(work "${CMAKE_BINARY_DIR}/bamboui-work")
    guoi_unpack_bamboui(source "${work}")
    guoi_fetch_archive(dawn "${GUOI_DAWN_URL}" "${GUOI_DAWN_SHA256}" "dawn-${GUOI_DAWN_TAG}.tar.gz")
    guoi_fetch_archive(glfw_as_it_comes "${GUOI_GLFW_URL}" "${GUOI_GLFW_SHA256}" "glfw-3.4.zip")
    # A copy, new each time, because a patch can not be applied twice.
    set(glfw "${work}/glfw")
    file(REMOVE_RECURSE "${glfw}")
    file(COPY "${glfw_as_it_comes}/" DESTINATION "${glfw}")
    guoi_patch("${glfw}" "${guoi_glfw_patch}")
    guoi_fetch_archive(freetype "${GUOI_FREETYPE_URL}" "${GUOI_FREETYPE_SHA256}" "freetype-2.13.2.tar.gz")
    guoi_fetch_archive(harfbuzz "${GUOI_HARFBUZZ_URL}" "${GUOI_HARFBUZZ_SHA256}" "harfbuzz-8.5.0.tar.xz")
    # bamboui turns its shaders into machine code with a program it only looks
    # for in its own folder, wherever it is told that Dawn is.
    file(COPY "${dawn}/bin/tint" DESTINATION "${source}/third_party/dawn/bin")
    message(STATUS "Building bamboui. This takes some minutes, and happens once.")
    # The parts left out are under a licence with a commercial limit, and unused.
    set(left_out aurora count_up dot_grid particles shiny_text spotlight_card tilted_card waves)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -S "${source}" -B "${work}/build" -G "${CMAKE_GENERATOR}"
            "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}" -DCMAKE_BUILD_TYPE=Release
            "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}" "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
            "-DCMAKE_C_COMPILER_LAUNCHER=${CMAKE_C_COMPILER_LAUNCHER}" "-DCMAKE_CXX_COMPILER_LAUNCHER=${CMAKE_CXX_COMPILER_LAUNCHER}"
            # FreeType asks for a CMake older than the one in use still supports.
            -DCMAKE_POLICY_VERSION_MINIMUM=3.5
            -DBAMBOO_HOT_REPL=OFF -DBAMBOO_BAKE_GLYPHS=OFF "-DBAMBOO_SKIP_COMPONENTS=${left_out}"
            "-DBAMBOO_DAWN_ROOT=${dawn}" "-DFETCHCONTENT_SOURCE_DIR_BAMBOO_GLFW=${glfw}"
            "-DFETCHCONTENT_SOURCE_DIR_BAMBOO_FREETYPE=${freetype}" "-DFETCHCONTENT_SOURCE_DIR_BAMBOO_HARFBUZZ=${harfbuzz}"
            -DFETCHCONTENT_FULLY_DISCONNECTED=ON
            # The files that put fonts into the library say nothing about the stack, and
            # Ubuntu's linker then lets the whole app run code from there. The rest is as for Guoi itself.
            -DCMAKE_SHARED_LINKER_FLAGS=-Wl,-z,noexecstack,-z,relro,-z,now
            # Only there to load fonts from the internet, which Guoi never does.
            -DCMAKE_DISABLE_FIND_PACKAGE_OpenSSL=ON
        COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND "${CMAKE_COMMAND}" --build "${work}/build" --target bamboo COMMAND_ERROR_IS_FATAL ANY)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" --install "${work}/build" --prefix "${GUOI_BAMBOUI_DIR}" --component bamboo-sdk --strip
        OUTPUT_QUIET COMMAND_ERROR_IS_FATAL ANY)
    file(COPY "${source}/assets/fonts/Inter-Regular.ttf" "${source}/assets/fonts/ObelMono-Regular.ttf"
        DESTINATION "${GUOI_BAMBOUI_DIR}/fonts")
    file(MAKE_DIRECTORY "${GUOI_BAMBOUI_DIR}/licences")
    set(licences "${GUOI_BAMBOUI_DIR}/licences")
    file(COPY_FILE "${source}/LICENSE" "${licences}/bamboui.txt")
    file(COPY_FILE "${source}/third_party/libvterm/LICENSE" "${licences}/libvterm.txt")
    file(COPY_FILE "${source}/third_party/nanosvg/LICENSE.txt" "${licences}/nanosvg.txt")
    file(COPY_FILE "${source}/node_modules/@proicons/react/LICENSE" "${licences}/proicons.txt")
    file(COPY_FILE "${source}/assets/fonts/ObelMono-OFL.txt" "${licences}/obel-mono.txt")
    file(COPY_FILE "${glfw}/LICENSE.md" "${licences}/glfw.txt")
    file(COPY_FILE "${freetype}/docs/FTL.TXT" "${licences}/freetype.txt")
    file(COPY_FILE "${harfbuzz}/COPYING" "${licences}/harfbuzz.txt")
    file(COPY_FILE "${GUOI_TREE_SITTER_DIR}/LICENSE" "${licences}/tree-sitter.txt")
    foreach(text IN LISTS GUOI_LICENCE_TEXTS)
        string(REPLACE "|" ";" text "${text}")
        list(GET text 0 name)
        list(GET text 1 address)
        list(GET text 2 sha256)
        guoi_download(licence "${address}" "${sha256}" "licence-${name}.txt")
        file(COPY_FILE "${licence}" "${licences}/${name}.txt")
    endforeach()
endfunction()

# Sets <out> to a fingerprint of the versions, our patches and this file.
function(guoi_bamboui_fingerprint out)
    set(all "${GUOI_BAMBOUI_SHA256}")
    foreach(part IN LISTS guoi_bamboui_patches ITEMS
            "${guoi_glfw_patch}" "${CMAKE_CURRENT_FUNCTION_LIST_FILE}" "${CMAKE_SOURCE_DIR}/cmake/Versions.cmake")
        file(SHA256 "${part}" print)
        string(APPEND all "${print}")
    endforeach()
    string(SHA256 all "${all}")
    set(${out} "${all}" PARENT_SCOPE)
endfunction()

# A folder without the note was built by hand and is used as it is.
guoi_bamboui_fingerprint(guoi_bamboui_wanted)
set(guoi_bamboui_note "${GUOI_BAMBOUI_DIR}/built-from.txt")
set(guoi_bamboui_found "${guoi_bamboui_wanted}")
if(EXISTS "${guoi_bamboui_note}")
    file(READ "${guoi_bamboui_note}" guoi_bamboui_found)
endif()
if(NOT EXISTS "${GUOI_BAMBOUI_DIR}/lib/libbamboo.so" OR NOT guoi_bamboui_found STREQUAL guoi_bamboui_wanted)
    guoi_build_bamboui()
    file(WRITE "${guoi_bamboui_note}" "${guoi_bamboui_wanted}")
endif()

add_library(bamboui SHARED IMPORTED GLOBAL)
set_target_properties(bamboui PROPERTIES
    IMPORTED_LOCATION "${GUOI_BAMBOUI_DIR}/lib/libbamboo.so"
    INTERFACE_INCLUDE_DIRECTORIES "${GUOI_BAMBOUI_DIR}/include"
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${GUOI_BAMBOUI_DIR}/include")
