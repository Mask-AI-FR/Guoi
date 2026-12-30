(setting_name) @property
(setting_value) @string
((setting_value) @number (#match? @number "^\\s*-?[0-9][0-9.]*\\s*$"))
((setting_value) @constant (#match? @constant "^\\s*(true|false|yes|no|on|off)\\s*$"))

; The parts of a file
(section (section_name (text) @name)) @symbol.heading
