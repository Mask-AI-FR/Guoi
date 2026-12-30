; inherits: css

; The file that comes with this parser counts on the one of CSS for these.
[(comment) (js_comment)] @comment
[(tag_name) (universal_selector)] @tag
(pseudo_element_selector (tag_name) @keyword)
[(property_name) (feature_name)] @property
(id_selector "#" @punctuation)
(string_value) @string
(function_name) @function
[
  (at_keyword) (important) (to) (from)
  "@charset" "@import" "@keyframes" "@media" "@namespace" "@plugin" "@supports" "and" "not" "only" "or" "when"
] @keyword

; Every variable starts with "@", and so do the words of CSS.
((at_keyword) @variable
  (#not-any-of? @variable "@charset" "@container" "@font-face" "@import" "@keyframes" "@layer" "@media" "@namespace" "@page" "@plugin" "@property" "@supports"))
(interpolation ["@{" "}"] @punctuation)
(interpolation (plain_value) @variable)

; .rounded(4px); looks like a class and is a call.
(mixin_statement (function_name) @function)
(mixin_statement (function_name (class_name) @function))
(mixin_definition (class_name) @function)
(mixin_definition "." @function)

(mixin_definition . (_) @name) @symbol.function
