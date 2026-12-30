[(comment) (block_comment)] @comment
(dis_expr) @comment.whole
[(str_lit) (char_lit) (path_lit)] @string
(format_specifier) @escape
[(num_lit) (complex_num_lit)] @number
(nil_lit) @constant
(kwd_lit) @constant
((sym_lit) @constant (#any-of? @constant "t" "T"))
((sym_lit) @constant (#match? @constant "^[+*].+[+*]$"))
((sym_lit) @keyword (#match? @keyword "^&"))

(list_lit . (sym_lit) @function)
((list_lit . (sym_lit) @operator) (#match? @operator "^[-+*/<>=]+$"))
((list_lit . (sym_lit) @keyword)
  (#any-of? @keyword "defvar" "defparameter" "defconstant" "defpackage" "defstruct" "defclass" "deftype" "defsetf" "in-package" "declare" "declaim" "let" "let*"
    "flet" "labels" "macrolet" "lambda" "if" "when" "unless" "cond" "case" "ecase" "typecase" "etypecase" "progn" "prog1" "block" "return" "return-from"
    "do" "do*" "dolist" "dotimes" "setf" "setq" "and" "or" "not" "quote" "function" "handler-case" "handler-bind" "unwind-protect" "multiple-value-bind"
    "destructuring-bind" "with-open-file" "with-slots" "eval-when" "require" "use-package"))
((list_lit . (sym_lit) @_def . (sym_lit) @type)
  (#any-of? @_def "defstruct" "defclass" "deftype" "define-record-type" "define-class" "cl-defstruct"))
; Lists that are no calls: parameters, and the names behind "let".
(defun_header lambda_list: (list_lit . (sym_lit) @parameter))
(defun_header lambda_list: (list_lit (list_lit . (sym_lit) @parameter)))
((list_lit . (sym_lit) @_let . (list_lit (list_lit . (sym_lit) @variable))) (#any-of? @_let "let" "let*" "do" "do*"))
((defun_header lambda_list: (list_lit . (sym_lit) @keyword)) (#match? @keyword "^&"))
(defun_keyword) @keyword
(defun_header function_name: (_) @function)
[(for_clause_word) (accumulation_verb) "loop" "do" "for" "and" "in" "from" "to" "while" "when" "finally" "with" "return" "=" "then"] @keyword

; Scheme and Emacs Lisp are read with this grammar too
((list_lit . (sym_lit) @keyword) (#match? @keyword "^(cl-)?def(alias|advice|const|custom|face|group|ine|macro|method|struct|subst|un|var)"))
((list_lit . (sym_lit) @keyword)
  (#any-of? @keyword "begin" "case-lambda" "delay" "else" "export" "guard" "import" "lambda*" "let*-values" "let-syntax" "let-values" "letrec" "letrec*"
    "library" "parameterize" "set!" "syntax-case" "syntax-rules" "use-modules" "condition-case" "if-let" "if-let*" "interactive" "pcase" "provide"
    "save-excursion" "save-match-data" "save-restriction" "setq-default" "setq-local" "when-let" "when-let*" "while" "with-current-buffer"
    "with-temp-buffer"))
((list_lit . (sym_lit) @_def . (sym_lit) @function . (list_lit . (sym_lit) @_what))
  (#any-of? @_def "define" "define-public") (#any-of? @_what "lambda*" "case-lambda"))
((list_lit . (sym_lit) @_def . (sym_lit) @function . (list_lit . (defun (defun_header (defun_keyword) @_what))))
  (#any-of? @_def "define" "define-public") (#eq? @_what "lambda"))

; The parts of a file
(list_lit (defun (defun_header function_name: (_) @name))) @symbol.function
((list_lit . (sym_lit) @_def . (sym_lit) @name) @symbol.type (#any-of? @_def "defstruct" "defclass" "deftype"))
((list_lit . (sym_lit) @_def . (list_lit . (sym_lit) @name)) @symbol.function
  (#any-of? @_def "define" "define*" "define-public" "define-inlinable" "define-syntax-rule"))
((list_lit . (sym_lit) @_def . (sym_lit) @name . (list_lit . (sym_lit) @_what)) @symbol.function
  (#any-of? @_def "define" "define-public") (#any-of? @_what "lambda*" "case-lambda"))
((list_lit . (sym_lit) @_def . (sym_lit) @name . (list_lit . (defun (defun_header (defun_keyword) @_what)))) @symbol.function
  (#any-of? @_def "define" "define-public") (#eq? @_what "lambda"))
((list_lit . (sym_lit) @_def . (sym_lit) @name) @symbol.function (#eq? @_def "define-syntax"))
((list_lit . (sym_lit) @_def . (sym_lit) @name) @symbol.type (#any-of? @_def "define-record-type" "define-class" "cl-defstruct"))
