; Names stay plain, so the values stand out.
(pair [(bare_key) (quoted_key) (dotted_key)] @property)
(pair (dotted_key [(bare_key) (quoted_key)] @property))
[(local_date) (local_time) (local_date_time) (offset_date_time)] @number

; The parts of a file
(table . "[" . (_) @name) @symbol.heading
(table_array_element . "[[" . (_) @name) @symbol.heading
