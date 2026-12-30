; inherits: cpp

((type_identifier) @keyword (#any-of? @keyword "cbuffer" "tbuffer" "technique" "technique10" "technique11" "pass"))
((call_expression function: (identifier) @type) (#match? @type "^(float|half|double|int|uint|bool|fixed)[1-4](x[1-4])?$"))
