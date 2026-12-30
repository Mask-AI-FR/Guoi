(declString (kString) @type)

; The parts of a file
(declType name: (_) @name type: [(declClass) (declIntf) (declHelper)]) @symbol.type
(defProc header: (declProc name: (_) @name)) @symbol.function
