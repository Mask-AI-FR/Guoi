[(line_comment) (block_comment) (shebang)] @comment
[(string_literal) (multiline_string_literal) (character_literal)] @string
(escape_sequence) @escape
(interpolation) @none
(interpolation ["${" "$" "}"] @punctuation)
[(number_literal) (float_literal)] @number

[
  "as" "as?" "by" "catch" "class" "companion" "const" "constructor" "crossinline" "do" "else" "enum" "for" "fun" "get" "if" "import"
  "in" "!in" "init" "inner" "interface" "is" "!is" "object" "package" "return" "set" "throw" "try" "typealias" "val" "var" "when" "where" "while"
  "finally" "return@" "dynamic" "abstract" "actual" "data" "expect" "external" "final" "infix" "inline" "internal" "lateinit" "open" "operator"
  "override" "private" "protected" "public" "sealed" "suspend" "tailrec" "vararg"
] @keyword
[
  (class_modifier) (member_modifier) (visibility_modifier) (function_modifier) (property_modifier) (inheritance_modifier) (parameter_modifier)
  (platform_modifier) (variance_modifier) (reification_modifier)
] @keyword

((identifier) @constant (#match? @constant "^[A-Z][A-Z0-9_]+$"))
((identifier) @constant (#any-of? @constant "true" "false" "null"))
((identifier) @keyword (#any-of? @keyword "break" "continue"))
(user_type (identifier) @type)
(type_parameter (identifier) @type)
(type_alias type: (identifier) @type)
(class_declaration name: (identifier) @type)
(object_declaration name: (identifier) @type)
(enum_entry (identifier) @constant)
(function_declaration name: (identifier) @function)
(call_expression . (identifier) @function)
(call_expression . (navigation_expression (identifier) @function .))
(infix_expression (_) . (identifier) @function . (_))
; A name with a big first letter that is called makes an object.
((call_expression . (identifier) @type) (#match? @type "^[A-Z]"))
(annotation "@" @decorator)
(annotation (user_type (identifier) @decorator))
(annotation (constructor_invocation (user_type (identifier) @decorator)))
(use_site_target) @decorator
(label) @constant

; java.util.List and Modifier.padding(): the small ones are packages, the big ones types.
((user_type (identifier) @variable . (identifier)) (#match? @variable "^[a-z]"))
((navigation_expression . (identifier) @type) (#match? @type "^[A-Z].*[a-z]"))
((navigation_expression (navigation_expression (identifier) (identifier) @type)) (#match? @type "^[A-Z].*[a-z]"))
((call_expression (navigation_expression (identifier) @type .)) (#match? @type "^[A-Z]"))

; arrayOf<Int>(x): with one value in the brackets the parser sees "smaller" and "bigger".
((binary_expression left: (binary_expression left: [(identifier) @function (navigation_expression (identifier) @function .)] "<" right: (identifier) @type)
  ">" right: (parenthesized_expression)) (#match? @type "^[A-Z]"))
((binary_expression left: (binary_expression left: (identifier) @type "<" right: (identifier) @_of) ">" right: (parenthesized_expression)) (#match? @_of "^[A-Z]") (#match? @type "^[A-Z]"))
((navigation_expression "::" (identifier) @keyword) (#eq? @keyword "class"))

; The parts of a file
(class_declaration name: (identifier) @name) @symbol.type
(object_declaration name: (identifier) @name) @symbol.type
(function_declaration name: (identifier) @name) @symbol.function
(secondary_constructor "constructor" @name) @symbol.method
