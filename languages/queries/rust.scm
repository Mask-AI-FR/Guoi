((identifier) @constant (#match? @constant "^[A-Z][A-Z\\d_]+$"))
(attribute_item) @decorator
(inner_attribute_item) @decorator
(attribute_item (attribute (identifier) @decorator))
(attribute_item (attribute (scoped_identifier) @decorator))
(inner_attribute_item (attribute (identifier) @decorator))
(lifetime) @type
(lifetime (identifier) @type)
(const_item name: (identifier) @constant)
(static_item name: (identifier) @constant)
[(integer_literal) (float_literal)] @number
; "ident" in "$name:ident"
(fragment_specifier) @type

; A called name with a big letter makes one of its kind.
((call_expression function: (identifier) @type) (#match? @type "^[A-Z]"))
(lifetime "'" @type)

((call_expression function: (scoped_identifier name: (identifier) @type)) (#match? @type "^[A-Z]"))

; The parts of a file
(function_item name: (identifier) @name) @symbol.function
(macro_definition name: (identifier) @name) @symbol.function
(struct_item name: (type_identifier) @name) @symbol.type
(enum_item name: (type_identifier) @name) @symbol.type
(union_item name: (type_identifier) @name) @symbol.type
(trait_item name: (type_identifier) @name) @symbol.type
(impl_item type: (_) @name) @symbol.type
(mod_item name: (identifier) @name body: (_)) @symbol.module
