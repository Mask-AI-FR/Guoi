; The parser calls every unknown name a function. Without knowing which names
; are variables, most of them would have the wrong colour.
(identifier) @variable
(call method: (identifier) @function)
; item.price reads like a field, and mostly is one
((call receiver: (_) method: (identifier) @variable !arguments !block) (#not-match? @variable "[!?]$"))
(method name: (identifier) @function)
(singleton_method name: (identifier) @function)
(setter (identifier) @function)
(alias (identifier) @function)
((identifier) @keyword (#any-of? @keyword "private" "public" "protected" "module_function" "raise" "loop"))
((identifier) @constant (#any-of? @constant "__FILE__" "__LINE__" "__dir__"))
(heredoc_beginning) @string
(heredoc_end) @string

(method name: (operator) @function)

[(class name: (constant) @type) (module name: (constant) @type)]

; The parts of a file
(class name: (_) @name) @symbol.type
(module name: (_) @name) @symbol.module
(method name: (_) @name) @symbol.function
(singleton_method name: (_) @name) @symbol.function

; <<~SQL ... SQL
((heredoc_body (heredoc_content) @injection.content (heredoc_end) @injection.language)
  (#not-any-of? @injection.language "QUERY" "TEXT" "TXT")
  (#set! injection.combined))
