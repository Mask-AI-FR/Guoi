# Languages

`languages/languages.json` lists every language Guoi knows, about two hundred. Ninety-six of them have a tree-sitter parser: a small library that is loaded when the first file of that language is opened. It gives colours, folds, functions and brackets. Without a parser a language still has simple colours (comments, texts, numbers, its keywords and, where the list says so, functions, types and decorators), folds by indentation and for blocks of comments, and a list of its functions and types when `defines` names the words in front of them; for that, two or three lines in the list are enough. 
The same simple colours fill the gaps where a parser does not understand something, like a dialect of SQL or a macro in C, and they are all there is for files of more than 16 MB and for what is nested more than 2,000 levels deep. Every line somebody is writing is such a gap for a moment. So the entry of a language with a parser also says what its words are, and says the same as the parser, else colours come and go while typing: `calls`, `types` and `decorators` for what the way a name is written tells, `own_types` for words like "error" in Go, and `names` for words that are only offered while typing, like `print` in Python.

## Add a language in five steps

1. **List it** in `languages/languages.json`. The top of that file explains each word. Take the `id` that language servers use.
2. **Choose a parser** in `cmake/ParserVersions.cmake`: an exact commit on GitHub or an exact version on crates.io, with the fingerprint of the download (`curl -L <address> | sha256sum`). It needs a finished `src/parser.c` (format 13 to 15) and a licence. Name it with `"parser"` in `languages.json`.
3. **Build.** The parser and its own questions about colours land in `resources/parsers/<parser>` of the build folder. Only new or changed parsers are compiled.
4. **Add a sample** of 10 to 20 lines to `tests/syntax/samples/code.txt` or `data.txt` (or `rare.txt`, for a language without a parser), with everything that is usual in that language. `guoi_syntax_tests` then says whether the parser stumbles, whether all questions are understood, and whether folds and functions fit.
5. **Look at it** in Guoi, dark and light, and correct what is wrong in `languages/queries/<parser>.scm`.

## A mistake in a parser

A parser is C code from somebody else that reads files from anybody, so a mistake in it is a door. `tests/syntax/deep_test.cpp` gives every parser files that are nested 600 levels deep and words of 3,000 letters. It found two that wrote behind the 1,024 bytes tree-sitter has for what they remember (Python and Typst). `tests/syntax/far_letters_test.cpp` gives them signs of icon fonts and flags, far behind the letters people write with: Bash, Zsh and Just looked those up in a table that ends at 255, and that ended the whole app. So in a scanner, `isdigit()` and its relatives are only for letters below 128; `iswdigit()` knows all of them. Two more (Astro and Perl) looked at the end of a list that may be empty, which stops the program. To correct one:

1. Write the change as `cmake/parsers/<parser>.patch` (paths from the top of the download, such as `a/src/scanner.c`), with the reason in front of it, and add `REPAIRED` to its line in `cmake/ParserVersions.cmake`.
2. When a newer version of the parser no longer needs the patch, take both away. A patch that does not fit stops the build.

`cmake/tree-sitter.patch` does the same for tree-sitter itself: it limits the work for many open brackets, and leaves the counter alone that two threads share.

## What `languages/queries/<parser>.scm` can say

Only what the parser's own files get wrong or leave out. A later question wins over an earlier one, and ours win over the parser's. A first line `; inherits: c, cpp` takes over the files of other parsers.

| Name | Meaning |
| --- | --- |
| `@keyword`, `@type`, `@string`, ... | a colour; all names are in `src/syntax/kinds.cpp` |
| `@none` | no colour, for something that has one by mistake |
| `@ignore` | the colour of what stands around it, like the colon in a title |
| `@comment.whole` | a comment, whatever stands inside: a part that is switched off, like `/-node` in KDL |
| `@symbol.function` around it, `@name` for its name | a part of the file: `function`, `method`, `type`, `module`, `heading`, or `other` (listed, but without a bar) |
| `@symbol.end` | the body, where the grammar puts it next to the function instead of inside |
| `@symbol.inside` | its functions belong to the file too: the script of a page |
| `@injection.content` with `@injection.language` or `(#set! injection.language "css")` | a part in another language. It starts without colours; Markdown, reStructuredText, AsciiDoc and LaTeX only add to those that are there |
| `(#set! injection.combined)` | all pieces of one text with code in the middle, like `"a ${b} c"` |
| `(#set! injection.page)` | all pieces of the file are one page, like the HTML around PHP |

Restraint looks better than a rainbow: plain names stay plain, brackets stay quiet, keys of data files have no colour.

## Templates

Pages and settings are often templates: `{{ name }}`, `{% if open %}`, `<%= price %>`, `${{ github.ref }}`. With `"slots": true` in the list, the parser of a language sees the file without these slots, so a Kubernetes chart is still YAML and a server page still HTML. In a page, `@if (open)`, `@endforeach` and the other words of Laravel, Angular and ASP.NET count as slots too (`src/syntax/directives.cpp`), and the C# in `@code { }` has simple colours. The words inside a slot have the colours of the entry `template`. A file whose name says nothing more (`letter.tmpl`) has colours only there; `nginx.conf.j2` or `page.tsx.hbs` opens like the file it becomes.

## Settings made of commands

Nginx, Apache, Caddy, HAProxy and tmux are read line by line: with `"commands": true` the first word of a line has the colour of a keyword and its values stay plain. Their files often end with `.conf` like many others. Then the first line tells (`starts`), and otherwise a word in the path (`paths`), such as `nginx/conf.d/shop.conf`.

## Borrowed parsers

A close relative may use the same parser: CSS uses the one of SCSS, Scheme the one of Lisp, OpenCL the one of C, Cuda, Metal and Arduino the one of C++, and Config (`.conf`, `.desktop`, `.service`, `.gitconfig`) the one of properties files, because it forgives the many ways people write such files.

## Without a parser on purpose

Fortran, F#, Crystal, Nim, Verilog and SystemVerilog: each parser is 6 to 18 MB of machine code, more than these languages are used. SQL (13 MB), Swift (8 MB) and Zsh (6 MB) stay because many people need them. Windows batch files have no good parser. Racket, indented Sass, BibTeX, Git's own small files and everything below "Simple colours are enough for these" in the list, from Ada and COBOL to Visual Basic, are well served by the simple colours.

## Smart help and snippets

`languages/servers.json` says which language server helps with a language and how Guoi gets it. `src/lsp/recipe.hpp` explains the fields. To add one, or to take a newer version:

1. Write exact addresses, each with its size in bytes and its fingerprint (`curl -L <address> | sha256sum`). Never "latest", and never the install script of a package. A server without a download of its own gets one sentence in `elsewhere` that says who can bring it.
2. When the server runs parts of a project by itself, such as `build.rs`, name them in `runs`. Guoi then asks before it starts. When it writes into the project or loads more later, one sentence in `note` says so before it is installed.
3. Red is for what is surely wrong. What only a type checker doubts becomes a warning in `settings`, if the server can do that (see `pyright`: as it comes, it finds 302 errors in the 266 files of a service that works).
4. In `settings`, `{home}` stands for the folder of the installed server and `"{python packages}"` for the packages in the `.venv` of the project.
5. Add a sample with a mistake and an unfinished word to `tests/lsp/real_servers_test.cpp`, then install and ask the real server (this uses the internet):
   `GUOI_SERVERS=<id> XDG_DATA_HOME=<an empty folder> guoi_lsp_tests --no-skip -tc="the servers*"`

`languages/snippets.json` holds the snippets. Its first lines explain it.
