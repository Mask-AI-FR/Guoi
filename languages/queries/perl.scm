[(comments) (pod_statement)] @comment
[
  (string_single_quoted) (string_double_quoted) (string_q_quoted) (string_qq_quoted) (backtick_quoted) (command_qx_quoted) (word_list_qw)
  (heredoc_start_identifier) (heredoc_body_statement) (heredoc_end_identifier)
] @string
[(pattern_matcher) (pattern_matcher_m) (regex_pattern_qr) (substitution_pattern_s) (transliteration_tr_or_y)] @string
(escape_sequence) @escape
(interpolation) @none
[(integer) (floating_point) (scientific_notation) (hexadecimal) (octal) (version)] @number
[(true) (false) (special_literal)] @constant

[
  "and" "bless" "cmp" "continue" "else" "elsif" "eq" "for" "foreach" "ge" "goto" "gt" "if" "last" "le" "lt" "ne" "next" "no" "not" "or" "package" "redo"
  "require" "return" "sub" "unless" "until" "use" "when" "while" "xor" "BEGIN" "END"
  "CHECK" "INIT" "UNITCHECK" "local" "my" "our" "state"
] @keyword
[(scope) (loop_control_keyword) (super)] @keyword

(package_name (identifier) @type)
(module_name) @type
(use_constant_statement "constant" @type)
(use_parent_statement "parent" @type)
(function_definition name: (identifier) @function)
(call_expression_with_bareword function_name: (identifier) @function)
(method_invocation function_name: (identifier) @function)
(use_constant_statement constant: (identifier) @constant)
(hash_access_variable key: (identifier) @property)
(label) @constant

; The parts of a file
(function_definition name: (identifier) @name) @symbol.function
(package_statement (package_name) @name) @symbol.module
