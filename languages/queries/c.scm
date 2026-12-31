(char_literal) @string
(escape_sequence) @escape
[(true) (false)] @constant
(preproc_def name: (identifier) @constant)
((preproc_def value: (preproc_arg) @number) (#match? @number "^[ \\t]*[0-9][0-9a-zA-Z.']*[ \\t]*$"))
((preproc_def value: (preproc_arg) @string) (#match? @string "^[ \\t]*\"[^\"]*\"[ \\t]*$"))
(enumerator name: (identifier) @constant)
(parameter_declaration declarator: (identifier) @parameter)
(parameter_declaration declarator: (pointer_declarator declarator: (identifier) @parameter))
["goto" "register" "restrict" "_Atomic" "_Noreturn" "noreturn" "alignas" "alignof" "offsetof" "defined"] @keyword
; Also in a line that is not finished yet
["signed" "unsigned" "long" "short"] @type
(ms_declspec_modifier "__declspec" @keyword)
; sizeof(Order) could be the size of a value too, and that is what the parser takes it for
((sizeof_expression value: (parenthesized_expression (identifier) @type)) (#match? @type "^([A-Z]$|[A-Z][A-Za-z0-9_]*[a-z]|.*_t$)"))
; OpenCL is read as C, and a word in front of the type confuses the parser
((type_identifier) @keyword (#any-of? @keyword "__kernel" "__global" "__local" "__constant" "__private"))
((identifier) @keyword (#any-of? @keyword "__kernel" "__global" "__local" "__constant" "__private"))
((ERROR (identifier) @type) (#any-of? @type "void" "bool" "char" "short" "int" "long" "float" "double"))
; [[nodiscard]] is what a decorator is elsewhere
(attribute_declaration ["[[" "]]"] @punctuation)
(attribute (identifier) @attribute)

; The parts of a file
(function_definition declarator: (function_declarator declarator: (identifier) @name)) @symbol.function
(function_definition declarator: (pointer_declarator declarator: (function_declarator declarator: (identifier) @name))) @symbol.function
(function_definition declarator: (pointer_declarator declarator: (pointer_declarator
  declarator: (function_declarator declarator: (identifier) @name)))) @symbol.function
(struct_specifier name: (type_identifier) @name body: (_)) @symbol.type
(union_specifier name: (type_identifier) @name body: (_)) @symbol.type
(enum_specifier name: (type_identifier) @name body: (_)) @symbol.type
(type_definition type: [(struct_specifier body: (_)) (union_specifier body: (_)) (enum_specifier body: (_))]
  declarator: (type_identifier) @name) @symbol.type
