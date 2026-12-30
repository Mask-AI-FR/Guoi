(enum_constant name: (identifier) @constant)

"super" @variable
; Only the last name in front of the brackets is called.
(unconditional_assignable_selector (identifier) @property)
(conditional_assignable_selector (identifier) @property)
((selector [(unconditional_assignable_selector (identifier) @function) (conditional_assignable_selector (identifier) @function)]) . (selector (argument_part)))
((unconditional_assignable_selector (identifier) @function) . (selector (argument_part)))
(cascade_section (cascade_selector (identifier) @property))
(cascade_section (cascade_selector (identifier) @function) . (argument_part))

(const_object_expression (type_identifier) . (identifier) @function)
(new_expression (type_identifier) . (identifier) @function)
((selector (unconditional_assignable_selector (identifier) @type)) . (selector (argument_part)) (#match? @type "^[A-Z]"))
((type_identifier) @variable . (type_identifier) (#match? @variable "^[a-z]"))

; The parts of a file. Where a function has a body, that is a neighbour.
(class_definition name: (identifier) @name) @symbol.type
(mixin_declaration (identifier) @name) @symbol.type
(extension_declaration name: (identifier) @name) @symbol.type
(enum_declaration name: (identifier) @name) @symbol.type
((method_signature (function_signature name: (identifier) @name)) @symbol.method . (function_body) @symbol.end)
((method_signature (getter_signature name: (identifier) @name)) @symbol.method . (function_body) @symbol.end)
((method_signature (setter_signature name: (identifier) @name)) @symbol.method . (function_body) @symbol.end)
(program ((function_signature name: (identifier) @name) @symbol.function . (function_body) @symbol.end))
