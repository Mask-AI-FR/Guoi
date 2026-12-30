(attribute "@" @decorator)
(attribute (user_type (type_identifier) @decorator))
(line_str_text) @string
(str_escaped_char) @escape

; A called name with a big letter makes one of its kind.
((call_expression . (simple_identifier) @type) (#match? @type "^[A-Z]"))
((call_expression . (simple_identifier) @keyword) (#eq? @keyword "defer"))
((simple_identifier) @keyword (#eq? @keyword "fallthrough"))
(init_declaration "init" @keyword)

; items[index] looks like a call to the parser.
(call_expression . (simple_identifier) @variable (call_suffix (value_arguments "[")))

((call_expression . (navigation_expression suffix: (navigation_suffix suffix: (simple_identifier) @type))) (#match? @type "^[A-Z]"))
(macro_invocation (simple_identifier) @function)

((navigation_expression target: (navigation_expression suffix: (navigation_suffix suffix: (simple_identifier) @type))) (#match? @type "^[A-Z].*[a-z]"))
(macro_invocation "#" @function)

; The parts of a file
(class_declaration name: (_) @name) @symbol.type
(protocol_declaration name: (_) @name) @symbol.type
(function_declaration name: (simple_identifier) @name) @symbol.function
(init_declaration "init" @name) @symbol.method
(deinit_declaration "deinit" @name) @symbol.method
; "var body: some View { ... }" is what a page looks like.
(property_declaration name: (pattern bound_identifier: (simple_identifier) @name) computed_value: (computed_property)) @symbol.method
