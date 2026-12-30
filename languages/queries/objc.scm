(char_literal) @string
(escape_sequence) @escape
(enumerator name: (identifier) @constant)
[
  "goto" "register" "restrict" "auto" "defined" "alignas" "alignof" "noreturn" "_Atomic" "_Noreturn" "__declspec"
  "@private" "@protected" "@public" "@package" "@encode" "#undef" "#elifdef" "#elifndef"
] @keyword
["long" "short" "signed" "unsigned"] @type
(method_definition ["-" "+"] @punctuation)
(method_declaration ["-" "+"] @punctuation)
(property_attribute (identifier) @keyword)

; The parts of a file
(class_interface . (identifier) @name) @symbol.type
(class_implementation . (identifier) @name) @symbol.type
(protocol_declaration . (identifier) @name) @symbol.type
(method_definition (identifier) @name) @symbol.method
(function_definition declarator: (function_declarator declarator: (identifier) @name)) @symbol.function
(function_definition declarator: (pointer_declarator declarator: (function_declarator declarator: (identifier) @name))) @symbol.function
