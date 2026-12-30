; inherits: c

((identifier) @keyword (#eq? @keyword "discard"))
((call_expression function: (identifier) @type) (#match? @type "^([biud]?vec|d?mat)[234](x[234])?$"))
(extension_behavior) @keyword
((preproc_call directive: (preproc_directive) @_version argument: (preproc_arg) @number) (#eq? @_version "#version"))
