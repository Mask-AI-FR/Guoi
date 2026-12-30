(interpolated_string_expression interpolator: (identifier) @string)

((identifier) @variable (#eq? @variable "super"))

; The parts of a file
(class_definition name: (identifier) @name) @symbol.type
(object_definition name: (identifier) @name) @symbol.type
(trait_definition name: (identifier) @name) @symbol.type
(enum_definition name: (identifier) @name) @symbol.type
(function_definition name: (identifier) @name) @symbol.function
