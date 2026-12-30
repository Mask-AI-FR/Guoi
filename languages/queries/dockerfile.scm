(image_name) @type
(image_tag) @string
(expose_port) @number
(param) @constant

; Commands are for the shell
((shell_command) @injection.content
  (#set! injection.language "bash")
  (#set! injection.include-children))

; The parts of a file
(from_instruction as: (image_alias) @name) @symbol.other
