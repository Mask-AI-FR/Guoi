; The parts of a file
(value_definition (let_binding pattern: (value_name) @name (parameter))) @symbol.function
(value_definition (let_binding pattern: (value_name) @name body: [(function_expression) (fun_expression)])) @symbol.function
(type_definition (type_binding name: (_) @name)) @symbol.type
(module_definition (module_binding (module_name) @name)) @symbol.module
