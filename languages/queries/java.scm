(marker_annotation "@" @decorator)
(annotation "@" @decorator)
(enum_constant name: (identifier) @constant)

[(record_declaration name: (identifier) @type) (compact_constructor_declaration name: (identifier) @type)]
(record_pattern (identifier) @type)
(method_reference "::" (identifier) @function)
((type_identifier) @keyword (#eq? @keyword "var"))
((identifier) @keyword (#eq? @keyword "default"))
(super) @variable

; java.util.List: the small ones are packages, the big ones types.
((scoped_type_identifier (type_identifier) @variable) (#match? @variable "^[a-z]"))
((field_access field: (identifier) @type) (#match? @type "^[A-Z].*[a-z]"))

; The parts of a file
(class_declaration name: (identifier) @name) @symbol.type
(interface_declaration name: (identifier) @name) @symbol.type
(enum_declaration name: (identifier) @name) @symbol.type
(record_declaration name: (identifier) @name) @symbol.type
(annotation_type_declaration name: (identifier) @name) @symbol.type
(method_declaration name: (identifier) @name) @symbol.method
(constructor_declaration name: (identifier) @name) @symbol.method
(compact_constructor_declaration name: (identifier) @name) @symbol.method
