["local" "declare" "readonly" "typeset" "unsetenv"] @keyword
((command_name (word) @keyword) (#any-of? @keyword "return" "break" "continue" "exit"))
["((" "))" "[[" "]]" "[" "]" "{" "}" "${" "$(" "$((" ";;"] @punctuation
((declaration_command (word) @constant) (#match? @constant "^[-+]"))
(test_operator) @constant
(number) @number
(regex) @string
(ansi_c_string) @string
(heredoc_end) @string
(special_variable_name) @variable

; The parts of a file
(function_definition name: (word) @name) @symbol.function

; psql <<SQL ... SQL
((heredoc_redirect (heredoc_body) @injection.content (heredoc_end) @injection.language)
  (#not-any-of? @injection.language "QUERY" "TEXT" "TXT")
  (#set! injection.include-children))
