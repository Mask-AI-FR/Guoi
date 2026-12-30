; Names stay plain, so the values stand out.
(block_mapping_pair key: (flow_node (plain_scalar (_) @property)))
(block_mapping_pair key: (flow_node [(double_quote_scalar) (single_quote_scalar)] @property))
(flow_pair key: (flow_node (plain_scalar (_) @property)))
(flow_pair key: (flow_node [(double_quote_scalar) (single_quote_scalar)] @property))
[(anchor) (alias)] @type
[(anchor_name) (alias_name)] @type
(tag) @type
["---" "..."] @punctuation

; What a build runs is a script. It starts below the "|".
((block_mapping_pair key: (flow_node) @_run value: (block_node (block_scalar) @injection.content))
  (#any-of? @_run "run" "script" "before_script" "after_script")
  (#offset! @injection.content 1 -1000 0 0) (#set! injection.language "bash"))

; The parts of a file
(stream (document (block_node (block_mapping (block_mapping_pair key: (flow_node) @name) @symbol.other))))
