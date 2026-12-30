; A name with a big letter that is called makes one of its kind.
((call function: (identifier) @type) (#match? @type "^[A-Z]"))

; A decorator is one thing for the parser, up to its last bracket.
(decorator) @none

; A decorator with its sign. What stands in its brackets is ordinary code.
(decorator "@" @decorator)
(decorator (identifier) @decorator)
(decorator (attribute) @decorator)
(decorator (attribute (identifier) @decorator))
(decorator (call function: (_) @decorator))
(decorator (call function: (attribute (identifier) @decorator)))

; Built-in types are types wherever they stand, also when they are called.
((identifier) @type
  (#any-of? @type "bool" "bytearray" "bytes" "complex" "dict" "float" "frozenset" "int" "list" "object" "set" "str" "tuple")
  (#not-has-parent? @type attribute keyword_argument))
(class_definition name: (identifier) @type)
(class_definition superclasses: (argument_list (identifier) @type))
((attribute attribute: (identifier) @type) (#match? @type "^[A-Z]") (#not-match? @type "^[A-Z][A-Z_0-9]+$"))
((attribute attribute: (identifier) @constant) (#match? @constant "^[A-Z][A-Z_0-9]+$"))

(parameters (identifier) @parameter)
(parameters (default_parameter name: (identifier) @parameter))
(parameters (typed_parameter (identifier) @parameter))
(parameters (typed_default_parameter name: (identifier) @parameter))
(keyword_argument name: (identifier) @parameter)
(type_alias_statement "type" @keyword)

((identifier) @constant (#any-of? @constant "NotImplemented" "Ellipsis"))

; The parts of a file
(function_definition name: (identifier) @name) @symbol.function
(class_definition name: (identifier) @name) @symbol.type
