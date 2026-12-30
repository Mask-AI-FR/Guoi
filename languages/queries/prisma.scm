(datasource_declaration (identifier) @type)
(generator_declaration (identifier) @type)
(model_declaration (identifier) @type)
(type_declaration (identifier) @type)
(enum_declaration (identifier) @type)
(enumeral (identifier) @constant)
(attribute "@" @decorator)
(attribute (identifier) @decorator)
(attribute (call_expression (identifier) @decorator))
(attribute (call_expression (member_expression (_) @decorator)))
(attribute (call_expression (member_expression "." @decorator)))
(block_attribute_declaration "@@" @decorator)
(block_attribute_declaration (call_expression (identifier) @decorator))

; The parts of a file
(datasource_declaration (identifier) @name) @symbol.other
(generator_declaration (identifier) @name) @symbol.other
(model_declaration (identifier) @name) @symbol.type
(type_declaration (identifier) @name) @symbol.type
(enum_declaration (identifier) @name) @symbol.type
