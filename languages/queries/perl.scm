; Everything about Perl: the parser's own questions ask about any node there is,
; which takes longer than reading a file of a thousand lines.
[(comment) (pod) (data_section)] @comment

[
  (string_literal) (interpolated_string_literal) (quoted_word_list) (command_string) (unterminated_quote)
  (heredoc_token) (command_heredoc_token) (heredoc_content) (heredoc_end)
  (match_regexp) (quoted_regexp) (substitution_regexp) (transliteration_expression)
  (attribute_value)
] @string
[
  (match_regexp operator: _ @string)
  (substitution_regexp operator: _ @string)
  (transliteration_expression operator: _ @string)
]
; Code in the middle of a text
[
  (scalar) (array) (hash) (arraylen) (array_element_expression) (hash_element_expression) (slice_expression)
  (scalar_deref_expression) (array_deref_expression)
] @none
[(number) (version)] @number
(boolean) @constant

[
  "use" "no" "require" "package" "class" "role" "sub" "method" "async" "extended" "field" "format"
  "my" "our" "local" "dynamically" "state" "undef"
  "if" "elsif" "unless" "else" "while" "until" "for" "foreach" "continue" "try" "catch" "finally" "defer" "do" "eval"
  "return" "last" "next" "redo" "goto" "await"
  "or" "xor" "and" "not" "eq" "ne" "cmp" "lt" "le" "ge" "gt" "isa" "x"
  (eof_marker)
] @keyword
(phaser_statement phase: _ @keyword)
(class_phaser_statement phase: _ @keyword)

((bareword) @constant (#match? @constant "^[A-Z][A-Z0-9_]+$"))
(use_statement
  module: (package) @_module
  [
    (list_expression . (autoquoted_bareword) @constant)
    (anonymous_hash_expression (list_expression (autoquoted_bareword) @constant . "=>"))
  ]
  (#eq? @_module "constant"))

["map" "grep" "sort"] @function
[(function) (method)] @function
(func0op_call_expression function: _ @function)
(func1op_call_expression function: _ @function)
(subroutine_declaration_statement name: (bareword) @function)
(method_declaration_statement name: (bareword) @function)

[
  (use_statement (package) @type)
  (package_statement (package) @type)
  (class_statement (package) @type)
  (role_statement (package) @type)
  (require_expression (bareword) @type)
  (method_call_expression invocant: (bareword) @type)
  (relational_expression operator: "isa" right: (bareword) @type)
]
(attribute_name) @attribute

; The parts of a file
(subroutine_declaration_statement name: (bareword) @name) @symbol.function
(method_declaration_statement name: (bareword) @name) @symbol.method
(package_statement (package) @name) @symbol.module
[(class_statement (package) @name) (role_statement (package) @name)] @symbol.type

; <<SQL ... SQL
((heredoc_content (heredoc_end) @injection.language) @injection.content
  (#not-any-of? @injection.language "QUERY" "TEXT" "TXT"))
; s/(\w+)/uc($1)/e
((substitution_regexp (replacement) @injection.content (substitution_regexp_modifiers) @_flags)
  (#match? @_flags "e")
  (#set! injection.language "perl"))
