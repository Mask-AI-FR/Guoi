(table_constructor ["{" "}"] @punctuation)
(object_type (identifier) @variable)
; Also in a statement that is not finished yet
[
  "and" "do" "else" "elseif" "end" "export" "for" "function" "if" "in" "local" "not" "or" "repeat" "return" "then" "type" "until" "while"
] @keyword
["any" "boolean" "never" "number" "string" "thread" "unknown"] @type

; The parts of a file
(type_definition name: (_) @name) @symbol.type
(function_declaration name: (_) @name) @symbol.function
(assignment_statement (variable_list . name: (_) @name) (expression_list . value: (function_definition))) @symbol.function
