; AsciiDoc inside of a paragraph or a title: a colon there is no sign.
":" @ignore

; "link" and "pass" are also words of every sentence.
(macro_name) @none
[(inline_macro (macro_name) @keyword) (stem_macro (macro_name) @keyword) (footnote (macro_name) @keyword) (macro_passthrough (macro_name) @keyword)]

; "link:prices.html[the prices]" is a link, "kbd:[Ctrl+S]" and "image:cake.png[A cake,200]" are none.
(inline_macro (attr) @none)
((inline_macro (macro_name) @_what (attr) @markup.link) (#any-of? @_what "link" "xref" "mailto"))
((inline_macro (macro_name) @_what (attr) @markup.raw) (#any-of? @_what "kbd" "btn" "menu"))
(footnote (attr) @none)
(term) @none
; "[.big]#sale#"
(roled_text (role) @tag.attribute)
