; inherits: c

(namespace_identifier) @module
((namespace_identifier) @type (#match? @type "^[A-Z]"))
(destructor_name (identifier) @function)
(operator_name) @function
(auto) @keyword
(concept_definition name: (identifier) @type)
["operator" "static_assert" "decltype" "asm"] @keyword
; CUDA is read as C++, and a word in front of the type confuses the parser
((type_identifier) @keyword (#any-of? @keyword "__global__" "__device__" "__host__" "__shared__" "__constant__" "__managed__"))
((identifier) @keyword (#any-of? @keyword "__global__" "__device__" "__host__" "__shared__" "__constant__" "__managed__"))

(raw_string_literal ["(" ")"] @string)

; std::ranges::sort(items): the last name is the one that is called.
(call_expression function: (qualified_identifier name: (qualified_identifier name: [
  (identifier) @function
  (qualified_identifier name: [(identifier) @function (qualified_identifier name: (identifier) @function)])
])))
(function_declarator declarator: (qualified_identifier name: (qualified_identifier name: [
  (identifier) @function
  (qualified_identifier name: (identifier) @function)
])))

; The parts of a file
(function_definition declarator: (function_declarator
  declarator: [(field_identifier) (qualified_identifier) (destructor_name) (operator_name) (template_function)] @name)) @symbol.method
(function_definition declarator: (pointer_declarator declarator: (function_declarator
  declarator: [(field_identifier) (qualified_identifier) (operator_name)] @name))) @symbol.method
(function_definition declarator: (reference_declarator (function_declarator
  declarator: [(identifier) (field_identifier) (qualified_identifier) (operator_name)] @name))) @symbol.method
(class_specifier name: (_) @name body: (_)) @symbol.type
(struct_specifier name: [(template_type) (qualified_identifier)] @name body: (_)) @symbol.type
(concept_definition name: (identifier) @name) @symbol.type
(namespace_definition name: (_) @name) @symbol.module
