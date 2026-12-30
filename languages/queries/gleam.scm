((constructor_name) @constant (#any-of? @constant "True" "False" "Nil"))

; The parts of a file
(function name: (identifier) @name) @symbol.function
(type_definition (type_name name: (type_identifier) @name)) @symbol.type
(type_alias (type_name name: (type_identifier) @name)) @symbol.type
