# The parser library and the test library. Neither has its own build here: one
# C file and one header are enough.

guoi_fetch_archive(guoi_tree_sitter_as_it_comes "${GUOI_TREE_SITTER_URL}" "${GUOI_TREE_SITTER_SHA256}"
    "tree-sitter-${GUOI_TREE_SITTER_VERSION}.tar.gz")
guoi_patched(GUOI_TREE_SITTER_DIR "${guoi_tree_sitter_as_it_comes}" "${CMAKE_SOURCE_DIR}/cmake/tree-sitter.patch")
add_library(tree_sitter STATIC "${GUOI_TREE_SITTER_DIR}/lib/src/lib.c")
target_include_directories(tree_sitter SYSTEM PUBLIC "${GUOI_TREE_SITTER_DIR}/lib/include"
    PRIVATE "${GUOI_TREE_SITTER_DIR}/lib/src")
target_compile_options(tree_sitter PRIVATE -w -O2)
target_compile_definitions(tree_sitter PRIVATE _POSIX_C_SOURCE=200112L _DEFAULT_SOURCE)
if(GUOI_SANITIZE STREQUAL "threads")
    # Trees that are alike share nodes, and a counter in each node tells who
    # frees it. A checker that does not see this counter takes the end of a
    # shared node for a mistake. It is all that tree-sitter calls "volatile";
    # the checker only understands the newer word.
    target_compile_options(tree_sitter PRIVATE -fsanitize=thread -fno-omit-frame-pointer -g1 -Dvolatile=_Atomic)
    # Questions belong to one thread until they are ready, and getting them
    # ready takes 35 times as long when it is watched: so that part is not.
    file(GLOB parts "${GUOI_TREE_SITTER_DIR}/lib/src/*.c")
    list(FILTER parts EXCLUDE REGEX "/lib\\.c$")
    set_target_properties(tree_sitter PROPERTIES SOURCES "${parts}")
    set_source_files_properties("${GUOI_TREE_SITTER_DIR}/lib/src/query.c" PROPERTIES COMPILE_OPTIONS -fno-sanitize=thread)
elseif(GUOI_SANITIZE)
    target_compile_options(tree_sitter PRIVATE -fsanitize=address -fno-omit-frame-pointer -g1)
endif()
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
