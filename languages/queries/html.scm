(attribute_name) @tag.attribute
(quoted_attribute_value) @string
(doctype) @keyword
(entity) @constant
["<" ">" "</" "/>" "<!"] @tag.delimiter

; The functions of a script belong to the page
(script_element (raw_text) @symbol.inside)
