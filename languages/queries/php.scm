(class_declaration name: (name) @type)
(interface_declaration name: (name) @type)
(trait_declaration name: (name) @type)
(enum_declaration name: (name) @type)
(enum_case name: (name) @constant)
; Also in a statement that is not finished yet
["abstract" "final" "private" "protected" "public" "readonly" "static"] @keyword

; #[Route("/orders")]
["#["] @decorator
(attribute_group "]" @decorator)
(attribute [(name) (qualified_name)] @decorator)
(attribute (qualified_name (name) @decorator))
; Classes that are only named
(base_clause [(name) @type (qualified_name (name) @type)])
(class_interface_clause [(name) @type (qualified_name (name) @type)])
(use_declaration [(name) @type (qualified_name (name) @type)])
(binary_expression "instanceof" [(name) @type (qualified_name (name) @type)])
(nullsafe_member_call_expression name: (name) @function)
(unset_statement "unset" @function)
; Also inside of a text: "{$order->total()}"
["->" "?->"] @operator

; Attribute::TARGET_CLASS, Store::class
((class_constant_access_expression . (name) @type) (#match? @type "^[A-Z]"))
((class_constant_access_expression (name) @keyword .) (#eq? @keyword "class"))
(bottom_type) @type
(nowdoc ["<<<" "'" (heredoc_start) (heredoc_end)] @string)

["\\"] @punctuation
(attribute (qualified_name ["\\" (namespace_name (name) @decorator)] @decorator))
(attribute (qualified_name (namespace_name "\\" @decorator)))

; <<<SQL ... SQL
([
  (heredoc (heredoc_body) @injection.content (heredoc_end) @injection.language)
  (nowdoc (nowdoc_body) @injection.content (heredoc_end) @injection.language)
]
  (#not-any-of? @injection.language "QUERY" "TEXT" "TXT")
  (#set! injection.include-children))

; The page around the code: a tag can open before a piece of code and close
; behind it, so all of it is read as one.
((text) @injection.content
  (#set! injection.language "html")
  (#set! injection.page))

; The parts of a file
(class_declaration name: (name) @name) @symbol.type
(interface_declaration name: (name) @name) @symbol.type
(trait_declaration name: (name) @name) @symbol.type
(enum_declaration name: (name) @name) @symbol.type
(method_declaration name: (name) @name) @symbol.method
(function_definition name: (name) @name) @symbol.function
