(Attribute (Name) @tag.attribute)
(AttValue) @string
(PseudoAtt (Name) @tag.attribute)
(PseudoAtt (PseudoAttValue) @string)
(CDStart) @punctuation
(CDSect "]]>" @punctuation)
(CData) @none
(EntityRef) @constant
(CharRef) @constant
(XMLDecl ["version" "encoding" "standalone"] @tag.attribute)
(XMLDecl [(VersionNum) (EncName) "'" "\""] @string)
(AttValue ["'" "\""] @string)
(PseudoAttValue ["'" "\""] @string)
(EntityRef ["&" (Name) ";"] @constant)
