# Downloads into one folder that several build folders can share.

set(GUOI_DOWNLOADS "${CMAKE_BINARY_DIR}/downloads" CACHE PATH "Where downloaded sources are kept")

# Sets <out> to a checked copy of the file at <url>.
function(guoi_download out url sha256 file_name)
    set(path "${GUOI_DOWNLOADS}/${file_name}")
    # Two parsers can come out of one archive, and several build folders share
    # the downloads: one step fetches it, the others wait and find it there.
    file(LOCK "${path}.lock" GUARD FUNCTION TIMEOUT 900)
    if(EXISTS "${path}")
        file(SHA256 "${path}" found)
        if(NOT found STREQUAL sha256)
            file(REMOVE "${path}")
        endif()
    endif()
    if(NOT EXISTS "${path}")
        message(STATUS "Downloading ${file_name}")
        file(DOWNLOAD "${url}" "${path}.part" EXPECTED_HASH SHA256=${sha256} TLS_VERIFY ON TIMEOUT 600 STATUS result)
        list(GET result 0 code)
        if(NOT code EQUAL 0)
            file(REMOVE "${path}.part")
            list(GET result 1 reason)
            message(FATAL_ERROR "Could not download ${url}: ${reason}")
        endif()
        file(RENAME "${path}.part" "${path}")
    endif()
    set(${out} "${path}" PARENT_SCOPE)
endfunction()

# Sets <out> to the only folder inside a checked archive, unpacked once.
function(guoi_fetch_archive out url sha256 file_name)
    guoi_download(archive "${url}" "${sha256}" "${file_name}")
    string(SUBSTRING "${sha256}" 0 12 short)
    set(target "${CMAKE_BINARY_DIR}/sources/${file_name}-${short}")
    if(NOT EXISTS "${target}/.unpacked")
        file(REMOVE_RECURSE "${target}")
        file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${target}")
        file(TOUCH "${target}/.unpacked")
    endif()
    file(GLOB inside LIST_DIRECTORIES true "${target}/*")
    list(FILTER inside EXCLUDE REGEX "/\\.unpacked$")
    list(LENGTH inside count)
    if(NOT count EQUAL 1)
        message(FATAL_ERROR "${file_name} does not hold exactly one folder")
    endif()
    set(${out} "${inside}" PARENT_SCOPE)
endfunction()

# Changes an unpacked archive with a patch of ours. Without the ceiling, git
# finds the repository around the build folder, takes the paths for files of
# that one, and changes nothing at all.
function(guoi_apply patch folder)
    find_package(Git REQUIRED)
    cmake_path(GET folder PARENT_PATH above)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E env "GIT_CEILING_DIRECTORIES=${above}" "${GIT_EXECUTABLE}" apply "${patch}"
        WORKING_DIRECTORY "${folder}" COMMAND_ERROR_IS_FATAL ANY)
endfunction()

# Sets <out> to a copy of the folder <source> with a patch of ours. The name of
# the copy holds the fingerprint of the patch, so a new patch gets a new copy.
function(guoi_patched out source patch)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${patch}")
    file(SHA256 "${patch}" print)
    string(SUBSTRING "${print}" 0 12 print)
    cmake_path(GET source FILENAME name)
    set(target "${CMAKE_BINARY_DIR}/sources/${name}-with-${print}")
    if(NOT EXISTS "${target}/.patched")
        file(REMOVE_RECURSE "${target}")
        file(COPY "${source}/" DESTINATION "${target}")
        guoi_apply("${patch}" "${target}")
        file(TOUCH "${target}/.patched")
    endif()
    set(${out} "${target}" PARENT_SCOPE)
endfunction()
