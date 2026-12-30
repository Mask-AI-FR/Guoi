; The parser's own colours end with a line that takes every name for a type.
(variable) @variable
(type/variable) @type
(signature) @none
(function name: (variable) @function)
(signature name: (variable) @function)
(signature names: (binding_list (variable) @function))
(declarations (bind name: (variable) @function))
(apply . [(expression/variable) @function (expression/qualified (variable) @function)])
((expression/variable) @function . (operator) @_before (#any-of? @_before "$" "<$>" "=<<"))
(infix_id [(variable) @function (qualified (variable) @function)])
((variable) @constant (#eq? @constant "otherwise"))

; The parts of a file
(function name: (variable) @name) @symbol.function
(declarations (bind name: (variable) @name) @symbol.function)
(data_type name: (name) @name) @symbol.type
(newtype name: (name) @name) @symbol.type
(type_synonym name: (name) @name) @symbol.type
(class name: (name) @name) @symbol.type
(instance name: (name) @name) @symbol.type
