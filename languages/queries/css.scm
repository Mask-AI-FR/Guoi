; What CSS, SCSS and Less have in common. No parser has this name: CSS is read
; by the one of SCSS, which knows more of today's CSS than the one for CSS only.

; A number and its unit are one thing for the reader.
[(integer_value) (float_value) (unit) (color_value)] @number
(color_value "#" @number)
[(class_name) (id_name)] @type
(pseudo_class_selector (class_name) @keyword)
(pseudo_element_selector (tag_name) @keyword)
(nesting_selector) @keyword
(attribute_name) @tag.attribute
(keyframes_name) @function
["[" "]"] @punctuation

; Words that are not from the language stay plain: red, auto, screen, $size.
(plain_value) @variable
(variable) @variable
(keyword_query) @variable
(attribute_selector (plain_value) @string)
((call_expression (function_name) @_name (arguments (plain_value) @string)) (#eq? @_name "url"))

; The parts of a file
(rule_set (selectors) @name) @symbol.other
(keyframes_statement (keyframes_name) @name) @symbol.other
(media_statement "@media" . (_) @name) @symbol.other
