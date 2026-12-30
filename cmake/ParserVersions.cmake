# Every language parser: where it comes from, its exact version and the
# fingerprint of the download. A different file at the same address stops the
# build. docs/LANGUAGES.md explains how to add one.
#
# guoi_parser(<library> <address> <commit or version> <SHA-256> [options])
#   BIG                   needs a gigabyte to compile: fewer at once
#   FOLDER <folder>       holds src/parser.c, when that is not at the top
#   QUERIES <places>...   folders or files with its questions, when not queries/; "none": all are ours
#   BASE <library>...     its colours build on those of these parsers
#   SCANNER <url> <hash>  the second half of the parser, when the download forgot it
#   LICENCE <url> <hash>  its licence, when the download holds none
#   REPAIRED              cmake/parsers/<library>.patch corrects a mistake in it

# The most used ones
guoi_parser(python github:tree-sitter/tree-sitter-python 26855eabccb19c6abf499fbc5b8dc7cc9ab8bc64
    43e71c4d0cbbd2350e83e0b2da3558eab09b8dc78153a8990508b0c9eec754e6 REPAIRED)
guoi_parser(javascript github:tree-sitter/tree-sitter-javascript 58404d8cf191d69f2674a8fd507bd5776f46cb11
    f3e51e9f7b129f62a817551ae22a878dac5c18d71c456d5ad73e9c82d687f33d)
guoi_parser(typescript github:tree-sitter/tree-sitter-typescript 75b3874edb2dc714fb1fd77a32013d0f8699989f
    96ce4d1b513767d414bcca408efd9b49879162cceecdbed79a88e8ad2184f385 FOLDER typescript BASE javascript)
guoi_parser(tsx github:tree-sitter/tree-sitter-typescript 75b3874edb2dc714fb1fd77a32013d0f8699989f
    96ce4d1b513767d414bcca408efd9b49879162cceecdbed79a88e8ad2184f385 FOLDER tsx BASE javascript)
guoi_parser(go github:tree-sitter/tree-sitter-go 2346a3ab1bb3857b48b29d779a1ef9799a248cd7
    94d08fc0f727a8dbe03203e2aaf1c5dc33a57e496b583049324eddc79769797b)
guoi_parser(rust github:tree-sitter/tree-sitter-rust 77a3747266f4d621d0757825e6b11edcbf991ca5
    dee82ddfd01bfc3a8ed201cc03b56448107d3217a4b3a7a8fc7fa6bc32b2405b)
guoi_parser(c github:tree-sitter/tree-sitter-c d15369af3cb6031badc69eb02c809f5894bd6234
    13cd24999a9b26ff00ac52d82b0073b8d6a917ee08eed7ea4894364cde71beaa)
guoi_parser(cpp github:tree-sitter/tree-sitter-cpp 70095df84e82f9d022ed884aaf6d002dca0cc11d
    d1e4104a5b93402e728c551a3c04014b3d3a6639dbf9920d22c9439c71da3fec BIG BASE c)
guoi_parser(html github:tree-sitter/tree-sitter-html 73a3947324f6efddf9e17c0ea58d454843590cc0
    892f6b732e08bcb90918a985fdee58d6a0fd7a90326af601a2536a5d477583fa)
guoi_parser(json github:tree-sitter/tree-sitter-json 254c42a6476413b776221e03982ac8ae159eeb72
    5735ec109268bdc25eb67875b96bc891de1f405253a1d3f9528a504249b0f832)
guoi_parser(bash github:tree-sitter/tree-sitter-bash a06c2e4415e9bc0346c6b86d401879ffb44058f7
    879e8951ea2cc82455407e3eda0293319657ec53e83191e0fb5a67430d10d804 REPAIRED)
guoi_parser(zsh crate:tree-sitter-zsh 0.64.3
    a6754e5a3ccff5f019acbf5c5f6ed249ab1381ca73677751f7acdcd4dc101c7c BIG REPAIRED)
guoi_parser(fish github:ram02z/tree-sitter-fish b7f1d682941e0c62dfcd6bf9ef481638351bab16
    74f7888b79069882065c3c446a184cd845f804f122eec4db43c0d7ce36b12059)
guoi_parser(nu github:nushell/tree-sitter-nu 99817023fe9be1c56d1723112b757a9aa6217f3c
    90a3f8d4243b05cc4000c2a9a9aafc9708b8ee21b3431d122f84f1bf8ba426ed QUERIES queries/nu)

# Apps, servers and scripts
guoi_parser(java github:tree-sitter/tree-sitter-java e10607b45ff745f5f876bfa3e94fbcc6b44bdc11
    95a46b6b7b545b48cd6c3a0d5b1014fed271a63a71164cdc4382d9d441e3609f)
guoi_parser(kotlin crate:tree-sitter-kotlin-ng 1.2.0
    b70e48bc1bce57a98eb6d0e6463dfcd12e56788e03b7a0e914df8d59ea3d4701 BIG LICENCE https://github.com/tree-sitter-grammars/tree-sitter-kotlin/raw/96e017a752d9f75a79ee64cc8cce4f299eb7f23b/LICENSE
    0eea8dc45e89deeb03c7799bbbc7b4688f365fb274562f4540ecfebdea82e727)
guoi_parser(swift crate:tree-sitter-swift 0.7.6
    5b1189cdad97549bf91142e96acc8f2fcebdb88a7ce6f3fd791031534028b0c1 BIG)
guoi_parser(c_sharp github:tree-sitter/tree-sitter-c-sharp 5d0a9d993d8b6d0c531979d3d27158c17a033679
    71496b4eee80f39997146b87f5e340267bcb674f1e7bcb440acf9490938e3e27 BIG QUERIES queries/highlights.scm)
guoi_parser(php github:tree-sitter/tree-sitter-php fe440b9e14feb12e63498e8287f4910d7009e0ae
    244b533df780de189ddff483146b729348b694b9744af8544a1337717557711f FOLDER php)
guoi_parser(ruby github:tree-sitter/tree-sitter-ruby ad907a69da0c8a4f7a943a7fe012712208da6dee
    f7aa2408f1b39922f85add38cacd60b59828a8222c609a240f08779d46d079d9 BIG)
guoi_parser(sql crate:tree-sitter-sequel 0.3.13
    711e236e1ae0708f911d8413c3b5656f522416cba683ea91589aebc49eda1b5a BIG)
guoi_parser(dart github:UserNobody14/tree-sitter-dart 0038280b774b65c1b89ba7fec50624d8baed9fe1
    7d9f51b4ff20756a21935ce69a2386e6db1e2fda325835d41790e745270e0db8)
guoi_parser(lua github:tree-sitter-grammars/tree-sitter-lua 2eb7203be0ef826d96b097b9d144a5f0ddb71b15
    0bfc5eaa49d590d50359bf61a51cd73d2916da5cc7d0ed69e76999442cc2083f)
guoi_parser(luau github:tree-sitter-grammars/tree-sitter-luau 8c7009de9cec5db2327ec70317104c3048027d2e
    6735e4d31c3a8733c3213c7097d263f92f3056c98c12b1b86c560b093917cf53)
guoi_parser(perl crate:ts-parser-perl 2.1.4
    84646e613a1fceede83453728d4ee3aa7339b816951e8f81a1ab4fa53a088197 REPAIRED QUERIES none)
guoi_parser(r github:r-lib/tree-sitter-r 58a22794466c0fc15b0d3b40531db751593721e8
    642b13978f724c78f067e6b17edd8ffff223c48e8ea09776324e1f4e8e75ca1c)
guoi_parser(julia github:tree-sitter/tree-sitter-julia e0f9dcd180fdcfcfa8d79a3531e11d99e79321d3
    13e604be147d4d42e3640857752acf57b99ab5df84f73a026a43558da7bc4e40 BIG)
guoi_parser(scala github:tree-sitter/tree-sitter-scala f1a92e8da826ef8125bc20bd89cecd284d467195
    9954f0e51b5b18c55efecc43259536c92caf17ebf90a0afeb388c7f8b7feccc9 BIG)
guoi_parser(groovy github:murtaza64/tree-sitter-groovy 2a6ddd558b6aa39c5b77d8db9fe9baf817486b2c
    00320c650fdf683337d8a1fffd2f2f36fd4606f26d77f154d3f0fb7b268a5892)

# Systems, games and hardware
guoi_parser(zig github:tree-sitter-grammars/tree-sitter-zig 6cf5c45cdfeaf7cb2691fb35927b4794380ae1f6
    170f6cbf950055e394527f98779a9a040d0c209e17bca230a7c9b67455295395)
guoi_parser(odin github:tree-sitter-grammars/tree-sitter-odin 5137c097d4817df3117165d8691eef81ad7b4bcd
    2a3b6d680d983d4539d594639a565e39d41aa77882c0a8b6713b7adc8911fb0f BIG)
guoi_parser(objc crate:tree-sitter-objc 3.0.2
    9ca8bb556423fc176f0535e79d525f783a6684d3c9da81bf9d905303c129e1d2 BIG BASE c LICENCE https://github.com/tree-sitter-grammars/tree-sitter-objc/raw/18802acf31d0b5c1c1d50bdbc9eb0e1636cab9ed/LICENSE
    099c44248f8cf353123211318680e93465587c005a4b3730ce8cb5334de043d6)
guoi_parser(glsl github:tree-sitter-grammars/tree-sitter-glsl efcc73be71fbe9aca568b6d0caf78c1db5c2404b
    d1a7660ab3661594204f63413550f2dfae61e5d776ad5cf37861e6a4bc3430bc BASE c)
guoi_parser(hlsl github:tree-sitter-grammars/tree-sitter-hlsl 5df514dff95c2af6ddafb75b7daafc524b4f4adc
    22d2122d67a55212bced8cad0aeeffc02c446e9ee14632a92e685f6231c8c299 BIG BASE cpp)
guoi_parser(wgsl github:szebniok/tree-sitter-wgsl 40259f3c77ea856841a4e0c4c807705f3e4a2b65
    ddd4a41dacb45e8c58a304312cb68994a8be65b6681c5402ef4492a05df7c407)
guoi_parser(gdscript github:PrestonKnopp/tree-sitter-gdscript 872e2e96905892c954da4101c74b884d0155f4d8
    e2b31943cc81564074db7f6a54aa542b85b3ebc4d130a2f867db1fa8a9bc6819)
guoi_parser(asm github:RubixDev/tree-sitter-asm 839741fef4dab5128952334624905c82b40c7133
    8edacba5d20eda20f65ed80a925e7ba1b035646bc576981d9483726f743ebbce QUERIES queries/asm)
guoi_parser(pascal github:Isopod/tree-sitter-pascal 576a5c2d1817ae4737e7159e72052eba9f0c6d82
    c55155c85cfca4fbd722665c9ddeded47fce7766de395847f26c14e32553cc3a)
guoi_parser(matlab github:acristoffers/tree-sitter-matlab 057bdcc339a102c17e6fe33573e098fa46ffd49e
    6537af31e2484777596e7e2dcac904ba3aeb59926791b977e85306615ae891d2 QUERIES queries/neovim)
guoi_parser(solidity github:JoranHonig/tree-sitter-solidity 048fe686cb1fde267243739b8bdbec8fc3a55272
    3a707b9277cd1d7c56439a6212953073c61732314fa08dcaad87a1010aaed90b)

# Functional ones
guoi_parser(haskell github:tree-sitter/tree-sitter-haskell 97288e585b0bd44199720280d067fa35bacd81ff
    303499ad970426c0f7a90652ec76d6fe4f43e37318c1774d4a9a5e4bb59af968 BIG)
guoi_parser(ocaml github:tree-sitter/tree-sitter-ocaml a1e3f86955c513cf6237c2d21c944414e9497bf2
    7f499ff9ff59ba9df120b6087db22db652757d0e6526aee46b7b8ca275ae28b1 BIG FOLDER grammars/ocaml)
guoi_parser(ocaml_interface github:tree-sitter/tree-sitter-ocaml a1e3f86955c513cf6237c2d21c944414e9497bf2
    7f499ff9ff59ba9df120b6087db22db652757d0e6526aee46b7b8ca275ae28b1 BIG FOLDER grammars/interface)
guoi_parser(elixir github:elixir-lang/tree-sitter-elixir 8361af680e6a25bd0cf2467f9134e452592fe841
    ad41e7bd386794d87b22f1bb5bbf8b9500dd631811d033d49935b4268c483af2 BIG)
guoi_parser(erlang github:WhatsApp/tree-sitter-erlang 4719fbf419c55d2487899c4f44e50b61a1b3989d
    fd44ba055855d331f952258f0abb7d6bbcefe0501ea788a177d1472eb19e3c15)
guoi_parser(gleam github:gleam-lang/tree-sitter-gleam fa6d0d94804f1b342e175865a3dbeb316ee5115e
    2331cdc6c07ae31b7c3067e5643445f3a1fd727e7f0c9879d6d17c850eb161dd)
guoi_parser(elm github:elm-tooling/tree-sitter-elm e1e8fea161a1e66f3997855d316be2a43e4e956f
    3e0e2562246e6b6f00e3a99ef8b71762ade4999874967743ec57ce3a25c491c5)
guoi_parser(clojure github:clj-commons/tree-sitter-clojure 56a4c9de7940d18bad086cce0815544e0ac2b7f6
    f22a91077bbb6dbce96b5604e8a409c4cbafc3b3ab063a8a17ad57c740150796)
guoi_parser(commonlisp crate:tree-sitter-commonlisp 0.4.1
    36c662ae95eee8c5ada519d4fe87261c5fbcc3ffaac4b10c03d460154cd6a9b2 LICENCE https://github.com/theHamsta/tree-sitter-commonlisp/raw/9db594efb43574c5fe4a1f880568b1f0d0ee6057/LICENSE.md
    00bb7f417416e8233ae465209e72eaa6162d53b061add7d9bed0238552a6fa0c)
guoi_parser(nix github:nix-community/tree-sitter-nix a122db16a4d7886c838f5ecc2183d38e35fdb921
    86abddfb87fff0138d7b5a1bc85dae1a18d624c9d872f3c63b68f334fad42003)

# Pages, styles and texts
guoi_parser(vue github:tree-sitter-grammars/tree-sitter-vue 8b28a02df3165b67723067d744b0c8987a6335ea
    20db12673ac52d4cd431f5e6aba50dfae7fe2c664702ae2b8bea581a55302e77 QUERIES queries/html_tags queries/vue)
guoi_parser(svelte github:tree-sitter-grammars/tree-sitter-svelte 15fc6d113b0ce365275981502b5b360aeb96eb9e
    86653310adb5a5bacaa3034a399a6918d04ff3e72fc189cad695e864921d4a0a BASE html)
guoi_parser(astro github:virchau13/tree-sitter-astro 213f6e6973d9b456c6e50e86f19f66877e7ef0ee
    0876aab720967ec051622593f558030ccc64ecc3c862707a41f89c8f197d9357 REPAIRED BASE html)
guoi_parser(scss crate:tree-sitter-scss-modern 0.4.1
    89bb3fbebb0fa29c2c5fd09ec5f2ff5f80f2a4d2edef4c5cfb8bb9bb06348984)
guoi_parser(less github:jimliang/tree-sitter-less e5ae6245f841b5778c79ac93b28fa4f56b679c5d
    93496df65d99fedb7258d2bc899ed74c1e0c65d5ba9499ea642b3b9b8b588606)
guoi_parser(xml github:tree-sitter-grammars/tree-sitter-xml e1c7ecca3858f3b014a5ac010eb297dea3d931f7
    02237b4920cd516e337f4e3f539b8a7605417ce8dbbfbe2bf6b6b623849f469e FOLDER xml QUERIES queries/xml)
guoi_parser(markdown github:tree-sitter-grammars/tree-sitter-markdown a17750cc77a990ed1995a148dc1fc32acc6929eb
    04cf7fd0a17f130e924726598d754092c352d1c2291dc03d4ff29027ab9cacf5 FOLDER tree-sitter-markdown QUERIES tree-sitter-markdown/queries)
guoi_parser(markdown_inline github:tree-sitter-grammars/tree-sitter-markdown a17750cc77a990ed1995a148dc1fc32acc6929eb
    04cf7fd0a17f130e924726598d754092c352d1c2291dc03d4ff29027ab9cacf5 FOLDER tree-sitter-markdown-inline QUERIES tree-sitter-markdown-inline/queries)
guoi_parser(rst github:stsewd/tree-sitter-rst a60f1070b824cb8bb8409b4b6d7da0d07997c30e
    e3956dc5bf0874de32c6cf3ef85819384b570c03194c78c00b3b220f0c3c83fc)
guoi_parser(asciidoc github:cathaysia/tree-sitter-asciidoc 64617307736c1c16b07537810b28ce6098a64066
    03d48e228bcedba9b983c69cae5a9e6ed1e7b703d6b193390da3b97be9f07fda FOLDER tree-sitter-asciidoc QUERIES tree-sitter-asciidoc/queries)
guoi_parser(asciidoc_inline github:cathaysia/tree-sitter-asciidoc 64617307736c1c16b07537810b28ce6098a64066
    03d48e228bcedba9b983c69cae5a9e6ed1e7b703d6b193390da3b97be9f07fda FOLDER tree-sitter-asciidoc_inline QUERIES tree-sitter-asciidoc_inline/queries)
guoi_parser(typst github:uben0/tree-sitter-typst 46cf4ded12ee974a70bf8457263b67ad7ee0379d
    0674b2bb9ab920f7fa83ffb6a42a320df14b783fbc7cabd25d71503865e7cd4b QUERIES queries/typst REPAIRED)
guoi_parser(latex crate:tree-sitter-latex 0.1.0
    d487325d598890a638805ee048d460ad6e60e5c6acf9ee68f361def902604368 BIG LICENCE https://github.com/latex-lsp/tree-sitter-latex/raw/1d8222213289185a99ca1098c4cd67742e4d71e6/LICENSE
    7174d0c27fa92745f89c7e64bdf3cdc94eacac77915cad97790d993cdc24a010
    SCANNER https://github.com/latex-lsp/tree-sitter-latex/raw/1d8222213289185a99ca1098c4cd67742e4d71e6/src/scanner.c
    8a7475b893beb61bd263d3e940a9b78e5b14590d6cc0e0a503f61b92eab198cd)

# Data, settings, building
guoi_parser(yaml github:tree-sitter-grammars/tree-sitter-yaml 53883504a69172b4d9e94684ebeacf0b53dc1d83
    581f728034b14a18a9ff5948ba120ad1e1d826f465898a98385c27aed7a36900)
guoi_parser(toml github:tree-sitter-grammars/tree-sitter-toml 3aed5691e5643ab85f524a36a3f9c825d3c89a4f
    657164a8636864ee9b18bb7ef0d55a2d01d7686ba4304751d65471a94ef27f0e)
guoi_parser(ini github:justinmk/tree-sitter-ini e4018b5176132b4f3c5d6e61cea383f42288d0f5
    f444e80e285393763a22931b192d4f883088c0f9c20561e8a77e2149bfc66bc9)
guoi_parser(properties github:tree-sitter-grammars/tree-sitter-properties 55f3787e8fe70348dad2b3a87a1ca0156fa74153
    0a6b8a9d14a426cf1d48a75ee651db1071113e16a6a9b17e01b2810d66bbe6a5)
guoi_parser(csv github:tree-sitter-grammars/tree-sitter-csv 8a3fa76c436c7774b65318ab3471678637169398
    7c78ffaf3a847d69563d8a674a876e16b207a29153474e68e971d94a988bf217 FOLDER csv QUERIES csv/queries)
guoi_parser(tsv github:tree-sitter-grammars/tree-sitter-csv 8a3fa76c436c7774b65318ab3471678637169398
    7c78ffaf3a847d69563d8a674a876e16b207a29153474e68e971d94a988bf217 FOLDER tsv QUERIES tsv/queries)
guoi_parser(graphql github:bkegley/tree-sitter-graphql 5e66e961eee421786bdda8495ed1db045e06b5fe
    ff542fddb51b1f1c110bb36fa16703d2212eeae0c0d12a2e1bf813c5f5db9507 QUERIES queries/graphql)
guoi_parser(proto github:coder3101/tree-sitter-proto d3bef82b0049d92d7f2f2b05870ff9b13c7f9eae
    23c835232dae5436ae86e536423f9dd17284ff12460a64fc5e4dcf392a29478a)
guoi_parser(prisma github:victorhqc/tree-sitter-prisma 3556b2c1f20ec9ac91e92d32c43d9d2a0ca3cc49
    9f89b34dffa3fcceb981b298927b0676596579a42a6a4919f7c3cbe4cfe074a8)
guoi_parser(diff github:tree-sitter-grammars/tree-sitter-diff 3f1a49f4033c037654cae6c5826d0d4a447f53cc
    b881cacb02267c104f42d7de0840a5b24be3647501f5327d408f062702c414a2 QUERIES queries/highlights.scm)
guoi_parser(dockerfile github:camdencheek/tree-sitter-dockerfile 971acdd908568b4531b0ba28a445bf0bb720aba5
    0263fd719ce93ea663847a49b501052c2b93853e33ffc5e8ddca3a739d7db246)
guoi_parser(make github:tree-sitter-grammars/tree-sitter-make b96175ccd8f5419a1b781db4551b19bce7540f5a
    01beb788124155fddb52224bffab23765d7d17779c97ee13880314727befac4c)
guoi_parser(cmake github:uyha/tree-sitter-cmake 5e38efc070e1c18c494b372cbca3472fc2595d7c
    71be98112021ca520c53f2bbcbfcb1ecdb3d81889a9499495e430b6a34c72e5e)
guoi_parser(just github:casey/tree-sitter-just 5685543a6e64f66335e25518c9ae8ffa1dae3d01
    80796f469a8456e75e11f430bbfe1299caaea92bce9784b4b6b6f2165b8b9a36 REPAIRED QUERIES queries/just)
guoi_parser(meson github:tree-sitter-grammars/tree-sitter-meson 6142ade1993c5ba4f4eaea28a58d08056177063c
    49a13f722189819e8602a500343b027e58b5c10aca634a169bca60a040999e77)
guoi_parser(kdl github:tree-sitter-grammars/tree-sitter-kdl d3943eaa8c4d200e1cd16b3b933f69f69f84bb82
    8bad96cf99c4fa927cba33975ff6701fdeb9a72a3c950f4ce7b8244bd9559f69)
guoi_parser(hcl github:tree-sitter-grammars/tree-sitter-hcl ab500d33245a48ddd76a95e75877c26711d31120
    ce816b8a12d2626151ece5c878724075dcf4aed7eb726a0ecaa6722d84ec4698 QUERIES queries/hcl)
guoi_parser(terraform github:tree-sitter-grammars/tree-sitter-hcl ab500d33245a48ddd76a95e75877c26711d31120
    ce816b8a12d2626151ece5c878724075dcf4aed7eb726a0ecaa6722d84ec4698 FOLDER dialects/terraform QUERIES queries/hcl queries/terraform)
guoi_parser(gomod github:camdencheek/tree-sitter-go-mod 2e886870578eeba1927a2dc4bd2e2b3f598c5f9a
    de080028f29c80b5ca16b8b5199a1ae5e19b04070160a74b7a9bfccf71a3c224)
guoi_parser(powershell github:airbus-cert/tree-sitter-powershell 65ea6919e816a7ac142acec7ee72757f89db8439
    ce077de1a8537476750152afa984346a65519b7b795348cc8fb7f1e0e28e4a4a)
guoi_parser(vim github:tree-sitter-grammars/tree-sitter-vim ba41904fb44cf53e4ca8bc0ea93715c55ad02b74
    f0f430a2bd6bb36fddfa5f6e55ab869d7228985d5eba62a55b5a3eaf38736025)
guoi_parser(query github:tree-sitter-grammars/tree-sitter-query c92c0dc9a685373e0e74cd81efc38dd19dd85199
    d93c544ef00c1f29cc3d462ea98033945b06781976d0b9b21539213fe67937d8 QUERIES queries/query)
