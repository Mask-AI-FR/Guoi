(alias) @type
(call target: (dot left: [(identifier) (dot)] right: (identifier) @property) .)
(keyword) @property
((keyword) @keyword (#match? @keyword "^(do|else|after|rescue|catch):"))

; item.price is a field more often than a call without brackets.
(call target: (dot left: [(identifier) (call) (unary_operator) (access_call)] right: (identifier) @property) .)

; The parts of a file
((call target: (identifier) @_def (arguments . (alias) @name)) @symbol.module
  (#any-of? @_def "defmodule" "defprotocol" "defimpl"))
((call target: (identifier) @_def (arguments . (string (quoted_content) @name))) @symbol.function
  (#any-of? @_def "test" "describe"))
((call target: (identifier) @_def (arguments . [
    (identifier) @name
    (call target: (identifier) @name)
    (binary_operator left: (call target: (identifier) @name))])) @symbol.function
  (#any-of? @_def "def" "defp" "defmacro" "defmacrop" "defguard" "defguardp" "defdelegate"))
