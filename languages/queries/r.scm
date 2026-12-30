; Also in a statement that is not finished yet
["else" "for" "function" "if" "in" "repeat" "while"] @keyword

(call function: (extract_operator rhs: (identifier) @function))

; The parts of a file
(binary_operator lhs: [(identifier) (string)] @name rhs: (function_definition)) @symbol.function
