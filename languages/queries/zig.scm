; The parts of a file
(function_declaration name: (identifier) @name) @symbol.function
(variable_declaration name: (identifier) @name value: [(struct_declaration) (enum_declaration) (union_declaration) (opaque_declaration)]) @symbol.type
(test_declaration [(string) (identifier)] @name) @symbol.function
