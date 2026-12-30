(variable_reference (word) @constant)
(automatic_variable) @constant
(automatic_variable ["@" "%" "<" "?" "^" "+" "/" "*" "D" "F"] @constant)
((rule (targets (word) @keyword)) (#match? @keyword "^\\.[A-Z_]+$"))
(recipe_line ["@" "-" "+"] @punctuation)
["include" "-include" "sinclude" "vpath" "private" "undefine" "define" "endef" "ifeq" "ifneq" "ifdef" "ifndef" "else" "endif" "override"] @keyword
"VPATH" @constant

; The parts of a file
((rule (targets . (word) @name)) @symbol.function (#not-match? @name "^\\.[A-Z_]+$"))
