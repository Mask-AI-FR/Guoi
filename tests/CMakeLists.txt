add_library(guoi_test_support STATIC support/bad_bytes.cpp support/main.cpp support/picture.cpp support/screen.cpp support/seen.cpp support/stage.cpp support/stage_pointer.cpp)
target_include_directories(guoi_test_support PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(guoi_test_support PUBLIC guoi_options doctest bamboui)

# Opens one part alone in a window. Not a test: for trying things out.
add_library(guoi_trial_support STATIC support/trial.cpp)
target_include_directories(guoi_trial_support PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(guoi_trial_support PUBLIC guoi_look guoi_keys guoi_platform)

foreach(module json platform text keys syntax look settings editor complete lsp project git terminal window)
    guoi_test(${module})
endforeach()
