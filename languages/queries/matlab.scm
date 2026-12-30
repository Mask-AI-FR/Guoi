(string ["'" "\""] @string)
; Also in a statement that is not finished yet
[
  "case" "catch" "classdef" "else" "elseif" "end" "enumeration" "events" "for" "function" "global" "if" "methods" "otherwise" "parfor" "persistent"
  "properties" "switch" "try" "while"
] @keyword

; The parts of a file
(function_definition name: (_) @name) @symbol.function
(class_definition name: (identifier) @name) @symbol.type
