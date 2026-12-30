; inherits: bash

; The parser gives a whole declaration the colour of a function.
(declaration_command) @none
["declare" "float" "integer" "local" "readonly" "typeset" "export"] @keyword
["always" "repeat" "coproc" "foreach" "end"] @keyword
(variable_ref) @none
(simple_variable_name) @property
(expansion_flags) @variable
; "if (( $+commands[git] ))"
(command_name (arithmetic_expansion) @none)
((command (word) @constant) (#match? @constant "^-"))
["`" "``"] @punctuation

; psql <<SQL ... SQL
((heredoc_redirect (heredoc_body) @injection.content (heredoc_end) @injection.language)
  (#not-any-of? @injection.language "QUERY" "TEXT" "TXT")
  (#set! injection.include-children))
