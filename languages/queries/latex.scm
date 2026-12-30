; The package brings no questions of its own.
[(line_comment) (block_comment)] @comment
(comment_environment (comment) @comment)

[(command_name) (operator)] @function
(_ command: _ @function)
(math_delimiter left_command: _ @function right_command: _ @function)
["\\item" "\\item*" "$" "$$" "\\(" "\\)" "\\[" "\\]" "=" "^" "_"] @punctuation
(enum_item command: _ @punctuation)
; What a command takes. The same signs in a sentence stay as plain as its words.
["{" "}"] @punctuation
(_ . "[" @punctuation "]" @punctuation .)

; What makes the document, as against what is written in it
[
  "\\documentclass" "\\usepackage" "\\RequirePackage" "\\begin" "\\end" "\\input" "\\include" "\\import" "\\subfile" "\\bibliography"
  "\\bibliographystyle" "\\addbibresource" "\\usetikzlibrary" "\\newcommand" "\\newcommand*" "\\renewcommand" "\\renewcommand*" "\\providecommand"
  "\\newenvironment" "\\renewenvironment" "\\newtheorem" "\\newtheorem*" "\\DeclareMathOperator" "\\DeclareMathOperator*" "\\def" "\\let"
  "\\part" "\\part*" "\\chapter" "\\chapter*" "\\section" "\\section*" "\\subsection" "\\subsection*" "\\subsubsection" "\\subsubsection*"
  "\\paragraph" "\\paragraph*" "\\subparagraph" "\\subparagraph*" "\\title" "\\author"
] @keyword

(begin name: (curly_group_text (text) @type))
(end name: (curly_group_text (text) @type))
[(path) (uri) (glob_pattern)] @string
(verbatim_environment (comment) @string)
[(argc) (placeholder)] @constant
(new_command_definition declaration: (curly_group_command_name (command_name) @function))
(environment_definition name: (curly_group_text (text) @type))
(theorem_definition name: (curly_group_text_list (text) @type))
(label_definition name: (curly_group_text (text) @constant))
(label_reference names: (curly_group_text_list (text) @constant))
(label_reference_range (curly_group_text (text) @constant))
(citation keys: (curly_group_text_list (text) @constant))
(color_reference name: (curly_group_text (text) @constant))
(color_definition name: (curly_group_text (text) @constant))

; One question for all of them: a question for each kind of heading costs ten
; times as much when the language is loaded.
((_ command: _ @_command text: (curly_group (_) @markup.heading))
  (#not-any-of? @_command "\\textcolor" "\\color" "\\colorbox" "\\mathcolor" "\\pagecolor"))

((generic_command command: (command_name) @_bold arg: (curly_group (_) @markup.strong)) (#any-of? @_bold "\\textbf" "\\mathbf" "\\textsc"))
((generic_command command: (command_name) @_slant arg: (curly_group (_) @markup.italic)) (#any-of? @_slant "\\emph" "\\textit" "\\textsl"))

; The parts of a file
((_ command: _ @_command text: (curly_group . (_) @name)) @symbol.heading
  (#any-of? @_command "\\part" "\\part*" "\\chapter" "\\chapter*" "\\section" "\\section*" "\\subsection" "\\subsection*"
    "\\subsubsection" "\\subsubsection*" "\\addpart" "\\addchap" "\\addsec"))

; Code in other languages
(minted_environment (begin language: (curly_group_text (text) @injection.language)) code: (source_code) @injection.content)
((pycode_environment code: (source_code) @injection.content) (#set! injection.language "python"))
((sagesilent_environment code: (source_code) @injection.content) (#set! injection.language "python"))
((sageblock_environment code: (source_code) @injection.content) (#set! injection.language "python"))
((luacode_environment code: (source_code) @injection.content) (#set! injection.language "lua"))
