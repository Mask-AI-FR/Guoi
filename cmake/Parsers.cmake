# One small library per language, loaded when a file of that language is
# opened, with the parser's own questions about colours next to it.
#
# A finished parser lives in GUOI_PARSERS_DIR/<name>-<fingerprint>. The
# fingerprint covers everything that went into it, so the folder is either
# right or not there: several build folders share them, and nothing is
# compiled twice.

set(GUOI_PARSERS_DIR "${CMAKE_BINARY_DIR}/parsers" CACHE PATH "Where finished parsers are kept")
set_property(GLOBAL APPEND PROPERTY JOB_POOLS guoi_big_parsers=2)

# guoi_parser(<library> <address> <version> <SHA-256> [options]), see ParserVersions.cmake
function(guoi_parser name address version sha256)
    cmake_parse_arguments(arg "BIG;REPAIRED" "FOLDER" "QUERIES;BASE;SCANNER;LICENCE" ${ARGN})
    guoi_parser_archive(url file "${address}" "${version}")
    if(NOT arg_FOLDER)
        set(arg_FOLDER ".")
    endif()
    if(NOT arg_QUERIES)
        set(arg_QUERIES queries)
    endif()
    # Big ones take minutes and gigabytes with -O2, for a parser that is no
    # faster in practice: its time goes into reading tables.
    set(flags -O2)
    if(arg_BIG)
        set(flags -O1)
    endif()
    set(archives "${url}|${sha256}|${file}|${arg_QUERIES}")
    foreach(base IN LISTS arg_BASE)
        get_property(of_base GLOBAL PROPERTY GUOI_PARSER_${base})
        list(PREPEND archives "${of_base}")
    endforeach()
    string(REPLACE ";" "," archives "${archives}")
    set_property(GLOBAL PROPERTY GUOI_PARSER_${name} "${archives}")

    set(all "3|${name}|${arg_FOLDER}|${archives}|${arg_LICENCE}|${flags}")
    if(arg_SCANNER)
        string(APPEND all "|${arg_SCANNER}")
    endif()
    set(repair "")
    if(arg_REPAIRED)
        set(repair "${CMAKE_SOURCE_DIR}/cmake/parsers/${name}.patch")
        file(SHA256 "${repair}" of_repair)
        string(APPEND all "|${of_repair}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${repair}")
    endif()
    string(SHA256 fingerprint "${all}")
    string(SUBSTRING "${fingerprint}" 0 12 fingerprint)
    set(finished "${GUOI_PARSERS_DIR}/${name}-${fingerprint}")
    set(recipe "${CMAKE_BINARY_DIR}/parser-steps/${name}.cmake")
    set(done "${CMAKE_BINARY_DIR}/parser-steps/${name}.done")
    configure_file("${CMAKE_SOURCE_DIR}/cmake/ParserRecipe.cmake.in" "${recipe}" @ONLY)
    set(pool "")
    if(arg_BIG)
        set(pool JOB_POOL guoi_big_parsers)
    endif()
    add_custom_command(OUTPUT "${done}"
        COMMAND "${CMAKE_COMMAND}" -D "RECIPE=${recipe}" -P "${CMAKE_SOURCE_DIR}/cmake/BuildParser.cmake"
        DEPENDS "${recipe}" "${CMAKE_SOURCE_DIR}/cmake/BuildParser.cmake"
        COMMENT "Parser for ${name}" ${pool} VERBATIM)
    set_property(GLOBAL APPEND PROPERTY GUOI_PARSER_STEPS "${done}")

    install(DIRECTORY "${finished}/" DESTINATION "share/guoi/parsers/${name}" PATTERN "licence.txt" EXCLUDE)
    install(FILES "${finished}/licence.txt" DESTINATION share/guoi/licences RENAME "tree-sitter-${name}.txt")
endfunction()

# "github:owner/name" with a commit, or "crate:name" with a version of crates.io.
function(guoi_parser_archive url file address version)
    if(address MATCHES "^github:(.+/(.+))$")
        string(SUBSTRING "${version}" 0 12 short)
        set(${url} "https://github.com/${CMAKE_MATCH_1}/archive/${version}.tar.gz" PARENT_SCOPE)
        set(${file} "${CMAKE_MATCH_2}-${short}.tar.gz" PARENT_SCOPE)
    elseif(address MATCHES "^crate:(.+)$")
        set(${url} "https://crates.io/api/v1/crates/${CMAKE_MATCH_1}/${version}/download" PARENT_SCOPE)
        set(${file} "${CMAKE_MATCH_1}-${version}.crate" PARENT_SCOPE)
    else()
        message(FATAL_ERROR "A parser comes from github: or crate:, not from ${address}")
    endif()
endfunction()

file(MAKE_DIRECTORY "${GUOI_RESOURCES}/parsers")
file(CREATE_LINK "${CMAKE_SOURCE_DIR}/languages" "${GUOI_RESOURCES}/languages" SYMBOLIC)
include(ParserVersions)
get_property(steps GLOBAL PROPERTY GUOI_PARSER_STEPS)
add_custom_target(guoi_parsers ALL DEPENDS ${steps})
install(DIRECTORY "${CMAKE_SOURCE_DIR}/languages" DESTINATION share/guoi)
# A test of the colours needs the parsers too.
add_dependencies(guoi_syntax guoi_parsers)
