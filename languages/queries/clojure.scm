(list_lit . (sym_lit) @function)
((list_lit . (sym_lit) @operator) (#match? @operator "^[-+*/<>=]+$"))
((list_lit . (sym_lit) @keyword)
  (#any-of? @keyword "ns" "def" "defn" "defn-" "defmacro" "defmulti" "defmethod" "defonce" "defprotocol" "defrecord" "deftype" "deftest" "declare"
    "let" "letfn" "fn" "if" "if-let" "if-not" "when" "when-let" "when-not" "cond" "condp" "case" "do" "doseq" "dotimes" "for" "loop" "recur" "try" "catch"
    "finally" "throw" "quote" "var" "new" "and" "or" "not" "->" "->>" "as->" "cond->" "some->" "require" "import" "use"))
((list_lit . (sym_lit) @_def . (sym_lit) @function)
  (#any-of? @_def "defn" "defn-" "defmacro" "defmulti" "defmethod" "deftest"))
((list_lit . (sym_lit) @_def . (sym_lit) @type)
  (#any-of? @_def "defprotocol" "defrecord" "deftype"))
(dis_expr) @comment.whole

; The parts of a file
((list_lit . (sym_lit) @_def . (sym_lit) @name) @symbol.function
  (#any-of? @_def "defn" "defn-" "defmacro" "defmulti" "defmethod" "deftest"))
((list_lit . (sym_lit) @_def . (sym_lit) @name) @symbol.type
  (#any-of? @_def "defprotocol" "defrecord" "deftype"))
