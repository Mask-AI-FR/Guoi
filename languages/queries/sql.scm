[(keyword_default) (keyword_desc) (keyword_asc) (keyword_null)] @keyword
(literal (keyword_null) @constant)
; "o." in front of a column says little; the table it stands for says more.
(field (object_reference (identifier) @variable))
(all_fields (object_reference (identifier) @variable))

; The parser has a group of its own for these.
[
  (keyword_terminated) (keyword_escaped) (keyword_unsigned) (keyword_nulls) (keyword_last) (keyword_delimited) (keyword_replication)
  (keyword_auto_increment) (keyword_collate) (keyword_concurrently) (keyword_engine) (keyword_always) (keyword_generated) (keyword_preceding)
  (keyword_following) (keyword_first) (keyword_current_timestamp) (keyword_immutable) (keyword_atomic) (keyword_parallel) (keyword_leakproof)
  (keyword_safe) (keyword_cost) (keyword_strict)
] @keyword
(interval) @string
(interval (keyword_interval) @type)
(create_function (object_reference name: (identifier) @function))
; @total is a variable of MySQL and of SQL Server.
((identifier) @variable (#match? @variable "^@"))
; Words of one dialect that the parser takes for the name of something
((identifier) @keyword (#any-of? @keyword
  "ATTACH" "BEGIN" "CONSTRAINT" "DELIMITER" "EXEC" "EXECUTE" "FROM" "GO" "LOGIN" "NOLOGIN" "PRAGMA" "PRINT" "SUPERUSER" "USAGE" "VALIDATE" "WHERE"))

((literal) @number (#match? @number "^[-+]\\s*[0-9.]+$"))

; The parts of a file
(create_table (object_reference) @name) @symbol.type
(create_view (object_reference) @name) @symbol.type
(create_materialized_view (object_reference) @name) @symbol.type
(create_type (object_reference) @name) @symbol.type
(create_function (object_reference) @name) @symbol.function
(cte . (identifier) @name) @symbol.other
