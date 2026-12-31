cmake_minimum_required(VERSION 3.28)
project(guoi VERSION 0.2.0 DESCRIPTION "A light desktop code editor" LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Guoi has no C++ modules. Looking for them reads every file twice, and ccache
# remembers nothing that was compiled that way.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
# The app and the tests sit next to resources/, where the app looks for its icons.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(GUOI_RESOURCES "${CMAKE_BINARY_DIR}/resources")
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(GUOI_TESTS "Build the tests" ON)
# Slower programs that stop at the first mistake: "memory" finds wrong use of
# memory and numbers, "threads" finds two threads at the same thing at once.
set(GUOI_SANITIZE "" CACHE STRING "Build with checkers: memory or threads (empty: none)")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Versions)
include(Fetch)
include(TreeSitter)
include(Bamboui)
include(Modules)

add_subdirectory(src)
include(Parsers)
include(Assets)
include(Install)

if(GUOI_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
