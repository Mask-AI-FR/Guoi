; Meson: the names in front of a colon stay plain, "and" is a word like "if".
["and" "or" "not" "in"] @keyword
[(formatunit) "@"] @none

; The parts of a file: what is built
((normal_command command: (identifier) @_call . (variableunit (string) @name)) @symbol.other
 (#any-of? @_call "both_libraries" "custom_target" "executable" "jar" "library" "run_target" "shared_library" "shared_module" "static_library"))
