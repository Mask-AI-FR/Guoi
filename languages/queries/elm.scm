(import) @keyword
[(eq) (arrow)] @operator
(colon) @punctuation
(operator_identifier) @operator
(union_variant) @none
(type_expression) @none
(type_ref) @none
(upper_case_identifier) @type
(module_declaration (upper_case_qid (upper_case_identifier) @module))
(import_clause (upper_case_qid (upper_case_identifier) @module))
(field_type name: (lower_case_identifier) @property)
(value_qid (dot) @punctuation)
(upper_case_qid (dot) @punctuation)

; The parts of a file
(value_declaration (function_declaration_left . (lower_case_identifier) @name)) @symbol.function
(type_alias_declaration name: (upper_case_identifier) @name) @symbol.type
(type_declaration name: (upper_case_identifier) @name) @symbol.type
