; Fish, with the colours of Bash: commands are blue, their options amber, plain words and names stay plain.
(variable_expansion) @variable
((command name: (word) @keyword) (#any-of? @keyword "set" "exit"))
((command argument: (word) @none) (#any-of? @none "-" "--"))
["=" "$"] @punctuation

; The parts of a file
(function_definition name: (_) @name) @symbol.function
