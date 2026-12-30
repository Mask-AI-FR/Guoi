# The parser library and the test library. Neither has its own build here: one
# C file and one header are enough.

guoi_fetch_archive(GUOI_TREE_SITTER_DIR "${GUOI_TREE_SITTER_URL}" "${GUOI_TREE_SITTER_SHA256}"
    "tree-sitter-${GUOI_TREE_SITTER_VERSION}.tar.gz")
add_library(tree_sitter STATIC "${GUOI_TREE_SITTER_DIR}/lib/src/lib.c")
target_include_directories(tree_sitter SYSTEM PUBLIC "${GUOI_TREE_SITTER_DIR}/lib/include"
    PRIVATE "${GUOI_TREE_SITTER_DIR}/lib/src")
target_compile_options(tree_sitter PRIVATE -w -O2)
target_compile_definitions(tree_sitter PRIVATE _POSIX_C_SOURCE=200112L _DEFAULT_SOURCE)
target_link_libraries(tree_sitter PUBLIC ${CMAKE_DL_LIBS})

find_package(PkgConfig REQUIRED)
pkg_check_modules(PCRE2 REQUIRED IMPORTED_TARGET libpcre2-8)

if(GUOI_TESTS)
    guoi_download(GUOI_DOCTEST_FILE "${GUOI_DOCTEST_URL}" "${GUOI_DOCTEST_SHA256}"
        "doctest-${GUOI_DOCTEST_VERSION}.h")
    configure_file("${GUOI_DOCTEST_FILE}" "${CMAKE_BINARY_DIR}/doctest/doctest/doctest.h" COPYONLY)
    add_library(doctest INTERFACE)
    target_include_directories(doctest SYSTEM INTERFACE "${CMAKE_BINARY_DIR}/doctest")
endif()
