(struct_declaration name: (identifier) @type)
(type_declaration (identifier) @type)
(type_constructor_or_function_call_expression (type_declaration (identifier) @function))
(attribute "@" @decorator)
["vec2" "vec3" "vec4" "mat2x2" "mat2x3" "mat2x4" "mat3x2" "mat3x3" "mat3x4" "mat4x2" "mat4x3" "mat4x4" "array"] @type

; A called name with a big letter makes one of its kind.
((type_constructor_or_function_call_expression (type_declaration (identifier) @type)) (#match? @type "^[A-Z]"))

; draw(1); as a statement: the parser misses an equals sign in it.
(assignment_statement (lhs_expression . (identifier) @function .) (compound_assignment_operator (MISSING "+=")))

; The parts of a file
(struct_declaration name: (identifier) @name) @symbol.type
(function_declaration name: (identifier) @name) @symbol.function
