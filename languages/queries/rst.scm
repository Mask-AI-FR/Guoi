; reStructuredText. The parser brings no questions of its own.
(title) @markup.heading
["adornment" "bullet" ".." "::"] @punctuation
(transition) @punctuation
(emphasis) @markup.italic
(strong) @markup.strong
(term) @markup.strong
[(literal) (literal_block) (doctest_block)] @markup.raw
(comment) @comment
[(reference) (standalone_hyperlink) (footnote_reference) (citation_reference) (substitution_reference) (inline_target)] @markup.link
(target (name) @markup.link)
(target (link) @markup.link)
(substitution_definition (substitution) @markup.link)
(footnote (label) @markup.link)
(citation (label) @markup.link)

; ":ref:`prices`", where most of these words lead to another place
(role) @keyword
(interpreted_text (role) "interpreted_text" @markup.link)
(field_name) @tag.attribute

; ".. image:: cake.png" and ".. autofunction:: shop.total"
(directive (type) @keyword)
((directive (type) @_type (body (arguments) @string))
 (#any-of? @_type "image" "figure" "include" "literalinclude" "code-block" "code" "sourcecode" "highlight" "raw" "csv-table"))
((directive (type) @_type (body (arguments) @function)) (#match? @_type "(function|method|decorator)$"))
((directive (type) @_type (body (arguments) @type)) (#match? @_type "(class|exception)$"))

; Code has its own parser. What stands in a note is text like the rest.
((directive (type) @_type (body (arguments) @injection.language (content) @injection.content))
 (#any-of? @_type "code-block" "code" "sourcecode"))
((directive (type) @_type (body (content) @injection.content))
 (#not-any-of? @_type "code-block" "code" "sourcecode" "raw" "math" "highlight" "literalinclude" "parsed-literal" "csv-table" "toctree")
 (#set! injection.language "rst"))
((directive (type) @_type (body (arguments) @injection.content))
 (#any-of? @_type "note" "warning" "tip" "hint" "important" "caution" "danger" "error" "attention" "seealso" "todo" "admonition")
 (#set! injection.language "rst"))

; The parts of a file
(section (title) @name @symbol.heading)
