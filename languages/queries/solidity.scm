(pragma_directive) @none
(solidity_version) @number
(solidity_version_comparison_operator) @operator
(solidity_version_comparison_operator _ @operator)
"mapping" @type
(type_name) @none
(type_name (primitive_type) @type)
(type_name (user_defined_type (identifier) @type))
(call_expression function: (expression (identifier) @function))
(emit_statement (expression (identifier) @function))
((identifier) @constant (#match? @constant "^[A-Z][A-Z0-9_]+$"))

; The parts of a file
(contract_declaration name: (identifier) @name) @symbol.type
(interface_declaration name: (identifier) @name) @symbol.type
(library_declaration name: (identifier) @name) @symbol.type
(struct_declaration name: (identifier) @name) @symbol.type
(enum_declaration name: (identifier) @name) @symbol.type
(function_definition name: (identifier) @name) @symbol.function
(modifier_definition name: (identifier) @name) @symbol.function
(constructor_definition "constructor" @name) @symbol.function
