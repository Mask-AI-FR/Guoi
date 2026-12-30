(directive) @none
(directive "@" @decorator (name) @decorator)
(directive_definition "@" @decorator (name) @decorator)
(enum_value (name) @constant)
(operation_definition (name) @function)
(fragment_definition (fragment_name (name) @function))
(fragment_spread (fragment_name (name) @function))

; The parts of a file
(object_type_definition (name) @name) @symbol.type
(interface_type_definition (name) @name) @symbol.type
(input_object_type_definition (name) @name) @symbol.type
(enum_type_definition (name) @name) @symbol.type
(union_type_definition (name) @name) @symbol.type
(scalar_type_definition (name) @name) @symbol.type
(operation_definition (name) @name) @symbol.function
(fragment_definition (fragment_name (name) @name)) @symbol.function
