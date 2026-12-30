(enum_member_declaration name: (identifier) @constant)
; Also in a statement that is not finished yet
[
  "abstract" "async" "extern" "file" "internal" "override" "partial" "private" "protected" "public" "readonly" "required" "sealed" "static" "virtual"
  "volatile"
] @keyword

["this" "base"] @variable
(shebang_directive) @comment

; A type with its namespace in front
(_ type: (qualified_name name: (identifier) @type))
(base_list (qualified_name name: (identifier) @type))
(is_expression right: [(identifier) @type (qualified_name name: (identifier) @type)])
(as_expression right: [(identifier) @type (qualified_name name: (identifier) @type)])

; The parts of a file
(namespace_declaration name: (_) @name) @symbol.module
(class_declaration name: (identifier) @name) @symbol.type
(struct_declaration name: (identifier) @name) @symbol.type
(interface_declaration name: (identifier) @name) @symbol.type
(record_declaration name: (identifier) @name) @symbol.type
(enum_declaration name: (identifier) @name) @symbol.type
(method_declaration name: (identifier) @name) @symbol.method
(constructor_declaration name: (identifier) @name) @symbol.method
(local_function_statement name: (identifier) @name) @symbol.function
