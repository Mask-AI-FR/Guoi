; Also in a statement that is not finished yet
[
  "abstract" "baremodule" "begin" "catch" "const" "do" "else" "elseif" "end" "export" "finally" "for" "function" "global" "if" "import" "let" "local"
  "macro" "module" "mutable" "primitive" "quote" "return" "struct" "try" "type" "using" "where" "while"
] @keyword

; A called name with a big letter makes one of its kind.
((call_expression . (identifier) @type) (#match? @type "^[A-Z]"))

((call_expression . (field_expression (identifier) @type .)) (#match? @type "^[A-Z]"))

; The parts of a file
(module_definition name: (_) @name) @symbol.module
(function_definition (signature (call_expression . (_) @name))) @symbol.function
(function_definition (signature (typed_expression (call_expression . (_) @name)))) @symbol.function
(function_definition (signature (where_expression (call_expression . (_) @name)))) @symbol.function
(macro_definition (signature (call_expression . (_) @name))) @symbol.function
(struct_definition (type_head) @name) @symbol.type
(abstract_definition (type_head) @name) @symbol.type
; area(r) = pi * r^2
(assignment . (call_expression . (identifier) @name)) @symbol.function
