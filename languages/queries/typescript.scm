(function_declaration name: (identifier) @function)
(generator_function_declaration name: (identifier) @function)
(function_signature name: (identifier) @function)
(method_signature name: (property_identifier) @function)
(abstract_method_signature name: (property_identifier) @function)
(decorator "@" @decorator)
(decorator (identifier) @decorator)
(decorator (call_expression function: (identifier) @decorator))
(enum_body name: (property_identifier) @constant)
(enum_assignment name: (property_identifier) @constant)
(string (escape_sequence) @escape)
((identifier) @constant (#match? @constant "^[A-Z][A-Z\\d_]+$"))
["module" "infer" "is" "asserts" "accessor" "global"] @keyword
["any" "boolean" "never" "number" "object" "string" "symbol" "unknown"] @type

(hash_bang_line) @comment
(regex "/" @string)
((identifier) @constant (#any-of? @constant "NaN" "Infinity"))
((identifier) @type (#any-of? @type "JSON" "URL"))

; `${Name}-id` as a type
(template_literal_type) @string
(template_type) @none
(template_type ["${" "}"] @punctuation)

; new THREE.Vector3(), Number.MAX_VALUE
(new_expression constructor: (member_expression property: (property_identifier) @type))
(binary_expression "instanceof" (member_expression property: (property_identifier) @type) .)
(extends_clause value: (member_expression property: (property_identifier) @type))
((call_expression function: (member_expression property: (property_identifier) @type)) (#match? @type "^[A-Z]"))
((member_expression property: (property_identifier) @constant) (#match? @constant "^[A-Z][A-Z0-9_]+$"))

((member_expression object: (member_expression property: (property_identifier) @type)) (#match? @type "^[A-Z].*[a-z]"))

; The parts of a file
(function_declaration name: (identifier) @name) @symbol.function
(generator_function_declaration name: (identifier) @name) @symbol.function
(method_definition name: (_) @name) @symbol.method
; const add = () => ..., also inside memo(...) and such
(lexical_declaration (variable_declarator name: (identifier) @name value: [(arrow_function) (function_expression)])) @symbol.function
(variable_declaration (variable_declarator name: (identifier) @name value: [(arrow_function) (function_expression)])) @symbol.function
(lexical_declaration (variable_declarator name: (identifier) @name
  value: (call_expression function: (_) @_around arguments: (arguments . [(arrow_function) (function_expression)])))
  (#any-of? @_around "memo" "forwardRef" "React.memo" "React.forwardRef" "useCallback" "observer" "debounce" "throttle")) @symbol.function
(expression_statement (assignment_expression left: (member_expression property: (property_identifier) @name)
  right: [(arrow_function) (function_expression)])) @symbol.function
(pair key: (property_identifier) @name value: [(arrow_function) (function_expression)]) @symbol.method
(class_declaration name: (type_identifier) @name) @symbol.type
(abstract_class_declaration name: (type_identifier) @name) @symbol.type
(public_field_definition name: (_) @name value: (arrow_function)) @symbol.method
(interface_declaration name: (type_identifier) @name) @symbol.type
(type_alias_declaration name: (type_identifier) @name) @symbol.type
(enum_declaration name: (identifier) @name) @symbol.type
(internal_module name: (_) @name) @symbol.module
(module name: (_) @name) @symbol.module
