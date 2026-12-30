; Nushell, with the colours of Bash: commands are blue, their options amber, plain words and names stay plain.
(shebang) @comment
(command arg_str: (val_string) @none)
(short_flag "-" @constant)
(short_flag name: (_) @constant)
(long_flag "--" @constant)
(long_flag name: (_) @constant)
(param_long_flag (long_flag_identifier) @none)
(param_short_flag (param_short_flag_identifier) @none)
(scope_pattern (_) @none)
(val_variable ["env" "in" "nu"] @variable)
(val_filesize unit: (_) @number)
(val_duration unit: (_) @number)
(attribute ["@" (attribute_identifier)] @decorator)
[(decl_def quoted_name: (_) @function) (decl_extern quoted_name: (_) @function)]
(decl_module unquoted_name: (_) @none)

; The parts of a file. A command of several words has quotes: def "shop open" [] { }
(decl_def unquoted_name: (_) @name) @symbol.function
(decl_def quoted_name: (_) @name) @symbol.function
(decl_extern unquoted_name: (_) @name) @symbol.function
(decl_extern quoted_name: (_) @name) @symbol.function
(decl_module unquoted_name: (_) @name) @symbol.module
(decl_module quoted_name: (_) @name) @symbol.module
