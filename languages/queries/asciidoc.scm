; AsciiDoc: as in Markdown, signs are quiet and only what stands out has a colour.
(document_title) @none
[(title_h0_marker) (title_h1_marker) (title_h2_marker) (title_h3_marker) (title_h4_marker) (title_h5_marker) (block_title_marker)] @punctuation
(document_title (line) @markup.heading)
(title1 (line) @markup.heading)
(title2 (line) @markup.heading)
(title3 (line) @markup.heading)
(title4 (line) @markup.heading)
(title5 (line) @markup.heading)
(block_title (line) @markup.strong)
[(firstname) (middlename) (lastname) (revnumber) (revdate) (revremark)] @none

(document_attr (attr_name) @tag.attribute)
(element_attr (attr_value) @string)
(attribute_name) @tag.attribute
(attribute_value) @none
(block_macro (target) @string)
[(element_attr_marker) (delimited_block_start_marker) (delimited_block_end_marker)] @punctuation
(admonition ":" @punctuation)
(listing_block_body) @markup.raw
(literal_block_body) @markup.raw
(ident_block) @markup.raw

; The parts of a file
(document_title (line) @name @symbol.heading)
(title1 (line) @name @symbol.heading)
(title2 (line) @name @symbol.heading)
(title3 (line) @name @symbol.heading)
(title4 (line) @name @symbol.heading)
(title5 (line) @name @symbol.heading)

; "[source,python]" names the language of what stands between the lines.
((section_block (element_attr (attr_value) @injection.language) (listing_block (listing_block_body) @injection.content))
 (#match? @injection.language "^(source)?,"))
