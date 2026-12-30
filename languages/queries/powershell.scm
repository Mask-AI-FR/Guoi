["in" "param"] @keyword
; Operators that are words
[
  "-and" "-or" "-xor" "-not" "-band" "-bor" "-bxor" "-as" "-is" "-isnot" "-in" "-notin" "-eq" "-ne" "-gt" "-ge" "-lt" "-le" "-like" "-notlike" "-match"
  "-notmatch" "-contains" "-notcontains" "-replace" "-split" "-join"
] @keyword

; The parts of a file
(function_statement (function_name) @name) @symbol.function
(class_statement . (_) @name) @symbol.type
(class_method_definition (simple_name) @name) @symbol.method
