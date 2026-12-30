# One static library per folder of src/, one test program per folder of tests/.
# New .cpp files are picked up on their own.

add_library(guoi_options INTERFACE)
target_include_directories(guoi_options INTERFACE "${CMAKE_SOURCE_DIR}/src")
target_compile_options(guoi_options INTERFACE
    -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor -Woverloaded-virtual
    -Wno-missing-field-initializers -fstack-protector-strong)
target_compile_definitions(guoi_options INTERFACE
    _GLIBCXX_ASSERTIONS GUOI_VERSION="${PROJECT_VERSION}"
    $<$<CONFIG:Release>:_FORTIFY_SOURCE=3>)
target_link_options(guoi_options INTERFACE -Wl,-z,relro,-z,now)
set(guoi_test_seconds 120)
if(GUOI_SANITIZE)
    set(checkers address,undefined)
    if(GUOI_SANITIZE STREQUAL "threads")
        set(checkers thread)
    endif()
    # A little speed, and enough names to find the place of a mistake.
    target_compile_options(guoi_options INTERFACE -fsanitize=${checkers} -fno-omit-frame-pointer -O1 -g1)
    target_link_options(guoi_options INTERFACE -fsanitize=${checkers})
    set(guoi_test_seconds 900)
endif()

# guoi_module(<name> [USES <module or library>...])
function(guoi_module name)
    cmake_parse_arguments(arg "" "" "USES" ${ARGN})
    file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/${name}/*.cpp")
    add_library(guoi_${name} STATIC ${sources})
    target_link_libraries(guoi_${name} PUBLIC guoi_options)
    foreach(used IN LISTS arg_USES)
        if(TARGET guoi_${used})
            target_link_libraries(guoi_${name} PUBLIC guoi_${used})
        else()
            target_link_libraries(guoi_${name} PUBLIC ${used})
        endif()
    endforeach()
endfunction()

# guoi_test(<module>): tests/<module>/*.cpp against that module. A file named
# trial.cpp becomes a program of its own that shows the module in a window.
function(guoi_test name)
    file(GLOB sources CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tests/${name}/*.cpp")
    list(FILTER sources EXCLUDE REGEX "/trial\\.cpp$")
    file(GLOB trial CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/tests/${name}/trial.cpp")
    if(trial)
        add_executable(guoi_${name}_trial ${trial})
        target_link_libraries(guoi_${name}_trial PRIVATE guoi_${name} guoi_trial_support)
    endif()
    if(NOT sources)
        return()
    endif()
    add_executable(guoi_${name}_tests ${sources})
    target_link_libraries(guoi_${name}_tests PRIVATE guoi_${name} guoi_test_support)
    add_test(NAME ${name} COMMAND guoi_${name}_tests)
    set_tests_properties(${name} PROPERTIES TIMEOUT ${guoi_test_seconds})
endfunction()
