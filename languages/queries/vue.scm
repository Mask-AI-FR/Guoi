; inherits: html

; @click, :disabled and v-if are attributes like the others.
(directive_attribute [":" "@" "#" "."] @tag.attribute)
(directive_attribute (directive_name) @tag.attribute)
(directive_attribute (directive_value) @tag.attribute)
(directive_attribute (directive_modifiers) @tag.attribute)
(directive_attribute (quoted_attribute_value "\"" @string))
