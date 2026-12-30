; inherits: css

(placeholder ["%" (identifier)] @type)
(interpolation ["#{" "}"] @punctuation)
[(parameter) (argument)] @variable
(map_pair key: (plain_value) @property)

(mixin_statement name: (identifier) @name) @symbol.function
(function_statement name: (_) @name) @symbol.function
