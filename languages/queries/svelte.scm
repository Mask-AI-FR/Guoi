; inherits: html

((style_element (raw_text) @injection.content) (#set! injection.language "css"))
((style_element (start_tag (attribute (attribute_name) @_attr (quoted_attribute_value (attribute_value) @injection.language)))
  (raw_text) @injection.content) (#eq? @_attr "lang"))

; What stands between { and }
((svelte_raw_text) @injection.content (#set! injection.language "typescript"))
