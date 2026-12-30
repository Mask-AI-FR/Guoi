; Typst, with the colours of Markdown and LaTeX: text, signs and the names of arguments stay plain.
["#" "$" "`" "```" "=" "==" "===" "====" "=====" "======"] @punctuation
(tagged field: (ident) @none)
(field field: (ident) @none)
(call item: (ident) @function)
(call item: (field field: (ident) @function))
[(letter) (symbol) (shorthand) (quote) (linebreak) (align) (wildcard)] @none
[(label) (ref)] @constant
(url) @markup.link
(term term: (_) @markup.strong)
(raw_blck lang: (ident) @string)
(unit) @number

; The parts of a file
(section (heading . (_) @name)) @symbol.heading
(let pattern: (call item: (ident) @name)) @symbol.function
(let pattern: (ident) @name value: (lambda)) @symbol.function

; Code that names its language
((raw_blck lang: (ident) @injection.language (blob) @injection.content))
