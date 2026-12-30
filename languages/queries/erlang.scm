(module_attribute name: (atom) @module)
(remote_module module: (atom) @module)
(record_field name: (atom) @property)
(record_name name: (atom) @type)

; The parts of a file
(fun_decl clause: (function_clause name: (atom) @name)) @symbol.function
(record_decl name: (atom) @name) @symbol.type
