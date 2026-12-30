((unquoted_argument) @number (#match? @number "^[0-9]+([.][0-9]+)*$"))

; The parts of a file
(function_def (function_command (argument_list . (argument) @name))) @symbol.function
(macro_def (macro_command (argument_list . (argument) @name))) @symbol.function
