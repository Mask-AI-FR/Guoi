(comment) @comment
[(string) (string_name) (node_path) (get_node)] @string
(escape_sequence) @escape
[(integer) (float)] @number
[(true) (false) (null)] @constant
[
  "and" "as" "await" "break" "class" "class_name" "const" "continue" "elif" "else" "enum" "extends" "for" "func" "get" "if" "in" "is" "match" "not" "or"
  "pass" "return" "set" "signal" "var" "when" "while"
] @keyword
[(static_keyword) (breakpoint_statement)] @keyword

((identifier) @constant (#match? @constant "^[A-Z][A-Z0-9_]+$"))
((identifier) @constant (#any-of? @constant "PI" "TAU" "INF" "NAN"))
((name) @constant (#match? @constant "^[A-Z][A-Z0-9_]+$"))
((identifier) @type (#any-of? @type "Vector2" "Vector3" "Color" "Node" "Node2D" "Node3D" "Array" "Dictionary" "String"))
(type) @type
(type (identifier) @type)
(class_name_statement name: (name) @type)
(class_definition name: (name) @type)
(enum_definition name: (name) @type)
(enumerator left: (identifier) @constant)
(function_definition name: (name) @function)
(constructor_definition "_init" @function)
(signal_statement name: (name) @function)
(call . (identifier) @function)
(base_call (identifier) @function)
(attribute_call . (identifier) @function)
(annotation "@" @decorator)
(annotation (identifier) @decorator)
(region_label) @comment

; The parts of a file
(class_definition name: (name) @name) @symbol.type
(function_definition name: (name) @name) @symbol.function
(constructor_definition "_init" @name) @symbol.function
