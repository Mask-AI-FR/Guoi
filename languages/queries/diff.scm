; Whole lines in the colour of what happened to them.
(addition) @diff.plus
(addition "+" @diff.plus)
(deletion) @diff.minus
(deletion "-" @diff.minus)
(new_file) @diff.plus
(new_file ["+++" (filename)] @diff.plus)
(old_file) @diff.minus
(old_file ["---" (filename)] @diff.minus)
(location) @function
(command) @markup.heading
(command ["diff" (argument) (filename)] @markup.heading)
(index) @comment
(index ["index" ".." (commit) (mode)] @comment)

; The parts of a file
(block (new_file (filename) @name)) @symbol.heading
