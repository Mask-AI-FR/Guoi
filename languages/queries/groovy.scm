(dotted_identifier (identifier) (identifier) @property)
(function_call function: (dotted_identifier (identifier) @function .))
(juxt_function_call function: (dotted_identifier (identifier) @function .))
; "it.price * 2" is read as a call with "* 2" behind it.
(juxt_function_call function: (dotted_identifier (identifier) @property .) args: (argument_list . (access_op)))

; The parts of a file: classes, functions, and the blocks of a build file
(class_definition name: (identifier) @name) @symbol.type
(function_definition function: (_) @name) @symbol.function
(source_file (juxt_function_call function: (identifier) @name args: (argument_list (closure))) @symbol.other)
