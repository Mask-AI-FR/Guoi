; inherits: typescript

; Tags inside the code
(jsx_opening_element ["<" ">"] @tag.delimiter)
(jsx_closing_element ["</" ">"] @tag.delimiter)
(jsx_self_closing_element ["<" "/>"] @tag.delimiter)
((jsx_opening_element name: (identifier) @tag) (#match? @tag "^[a-z]"))
((jsx_closing_element name: (identifier) @tag) (#match? @tag "^[a-z]"))
((jsx_self_closing_element name: (identifier) @tag) (#match? @tag "^[a-z]"))
(jsx_attribute (property_identifier) @tag.attribute)
(html_character_reference) @constant
