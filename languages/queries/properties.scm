((value) @number (#match? @number "^\\s*-?[0-9][0-9.]*\\s*$"))
((value) @constant (#match? @constant "^\\s*(true|false|yes|no|on|off)\\s*$"))

; Config files: [parts], "Name[fr]=...", ";" comments, brackets around a group
((property (key (index) @type) @_key) (#match? @_key "^\\["))
((property (key) @_key @comment (value) @comment) (#match? @_key "^;"))
((key) @comment (#match? @comment "^;"))
([(key) (value)] @punctuation (#match? @punctuation "^[][{}();,]+$"))

; The parts of a file
((property (key (index) @name) @_key) @symbol.heading (#match? @_key "^\\["))
