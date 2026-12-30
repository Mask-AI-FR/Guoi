(function_declaration name: (identifier) @function)
(generator_function_declaration name: (identifier) @function)
(class_declaration name: (identifier) @type)
(formal_parameters (identifier) @parameter)
(decorator "@" @decorator)
(decorator (identifier) @decorator)
(decorator (call_expression function: (identifier) @decorator))
(string (escape_sequence) @escape)

(hash_bang_line) @comment
(regex "/" @string)
((identifier) @constant (#any-of? @constant "NaN" "Infinity"))
((identifier) @type (#any-of? @type "JSON" "URL"))

; new THREE.Vector3(), Number.MAX_VALUE
(new_expression constructor: (member_expression property: (property_identifier) @type))
(binary_expression "instanceof" (member_expression property: (property_identifier) @type) .)
(class_heritage (member_expression property: (property_identifier) @type))
((call_expression function: (member_expression property: (property_identifier) @type)) (#match? @type "^[A-Z]"))
((member_expression property: (property_identifier) @constant) (#match? @constant "^[A-Z][A-Z0-9_]+$"))

((member_expression object: (member_expression property: (property_identifier) @type)) (#match? @type "^[A-Z].*[a-z]"))

; Tags inside the code
(jsx_opening_element ["<" ">"] @tag.delimiter)
(jsx_closing_element ["</" ">"] @tag.delimiter)
(jsx_self_closing_element ["<" "/>"] @tag.delimiter)
((jsx_opening_element name: (identifier) @tag) (#match? @tag "^[a-z]"))
((jsx_closing_element name: (identifier) @tag) (#match? @tag "^[a-z]"))
((jsx_self_closing_element name: (identifier) @tag) (#match? @tag "^[a-z]"))
(jsx_attribute (property_identifier) @tag.attribute)
(html_character_reference) @constant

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
(class_declaration name: (identifier) @name) @symbol.type
(field_definition property: (_) @name value: (arrow_function)) @symbol.method
