; The parser paints a block of code as one text. Its own language does better.
(code_fence_content) @none
(info_string) @string
(pipe_table_header (pipe_table_cell) @markup.strong)
(pipe_table_delimiter_cell) @punctuation
(task_list_marker_checked) @constant
(task_list_marker_unchecked) @constant
(html_block) @none

; The parts of a file
(section . (atx_heading heading_content: (_) @name)) @symbol.heading
(section . (setext_heading heading_content: (_) @name)) @symbol.heading
