(table_constructor ["{" "}"] @punctuation)
; Also in a statement that is not finished yet
["and" "do" "else" "elseif" "end" "for" "function" "goto" "if" "in" "local" "not" "or" "repeat" "return" "then" "until" "while"] @keyword

; The parts of a file
(function_declaration name: (_) @name) @symbol.function
(assignment_statement (variable_list . name: (_) @name) (expression_list . value: (function_definition))) @symbol.function
(field name: (identifier) @name value: (function_definition)) @symbol.function
