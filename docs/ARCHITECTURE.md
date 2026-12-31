# How Guoi is built

Guoi is one C++20 program. It draws its window with
[bamboui](https://github.com/Scrakk-Team/bamboui) and has no web page inside.

## Parts

Each folder of `src/` is one library with one job. Dependencies go one way,
from the top of this table to the bottom; `src/CMakeLists.txt` is the full list.

| Folder | Job |
| --- | --- |
| `app` | reads the command line and opens the window |
| `window` | puts all parts together: title bar, side bar, tabs, status bar, finding commands, running programs |
| `lsp` | talks to language servers; the list of problems |
| `complete` | the list of suggestions while typing |
| `git` | changes, commits, branches, line by line differences |
| `project` | the tree of files, finding files, searching text |
| `editor` | the text of one file with undo, and the code on screen |
| `terminal` | terminals and running programs |
| `settings` | what the user chose, and what Guoi remembers |
| `look` | every colour, size, icon and basic part of the screen |
| `syntax` | languages, colours, folds and functions |
| `keys` | shortcuts and commands |
| `text` | text as a value, columns, finding words or a pattern, file encodings |
| `platform` | files, other programs, helper threads |
| `json` | reading and writing JSON |

A part never reaches up. When it needs something from above, it takes a
function for it (`Hooks` in the headers), and `window` connects the two.

## Threads

Everything on screen, and every object in the headers unless they say
otherwise, belongs to the window thread. Slow work runs through
`platform::in_background()` and hands its result back with
`platform::on_window()`. `text::Text` is what crosses between threads: a copy
costs nothing and never changes.

The helper thread that did the last piece of work gives memory back to the system
(`platform::give_memory_back()`) when nothing new comes for three seconds, once.
Without that Guoi keeps what a closed file took: 800 MB after one of 5 MB.

A callback may arrive after its owner is gone. Owners keep their state in a
`std::shared_ptr` and give callbacks a `std::weak_ptr`.

The app ends without waiting for its helper threads. Work that must not stop half
way keeps a `platform::must_finish()` as long as it runs, and the end waits for
that: every file that is being written, and a new name in many files.

## Drawing

bamboui builds the whole tree of the window again after `platform::repaint()`,
and draws nothing while nothing changes. A `build()` function only reads state.
Lists build just the rows that can be seen.

A field can have the keyboard only once it is built, but people type on right
after the shortcut that opens it. Keys therefore wait after `focus_edit()`,
`fill_field()` and `request_focus()` until the keyboard is there. Who asks for it
only while building calls `look::hold_typing()` when it opens.

bamboui shows the mouse icon for text over all of an area that has the keyboard,
also when that is a list or the settings page. So everything that is no text asks
for its own: the arrow, and the hand where a click does something. The tests in
`tests/window/long_lists_test.cpp` go over the whole window and find a place that
forgot it.

The desktop draws no title bar and no edge, so the round corners are our own.
`bamboo::cut_window_corners()` takes away what lies outside of them, as the last
step before a frame is shown, and one sees what is behind the window there. It
needs a desktop on X11 that blends windows, and a window with see-through pixels,
which GLFW only makes with `cmake/glfw-see-through.patch`. Without these the
corners stay filled. A window that fills the screen has square ones.

## The window

| Class | Job |
| --- | --- |
| `MainWindow` | draws the frame and hands keys to commands |
| `Workspace` | one open folder with everything opened in it; another folder makes a new one |
| `FolderParts` | what a folder has: its files, search, Git, terminals, servers |
| `OpenFiles`, `Tabs` | reading files and showing them in tabs |
| `TextFile` | one text: the words, colours, view, suggestions, help, and what the disk had |

* Every shortcut comes from one list of commands (`src/window/commands.cpp`),
  with the user's own keys in it. None of them runs while a menu or a question
  is open. While the field that finds everything or the dialog for folders is
  open, only the one that closes the window does, and the keys of that field.
* Themes (`src/look/themes.*`) define UI, code and terminal colours together,
  and `tests/look/contrast_test.cpp` checks every text in every theme for
  readability. `settings.json` remembers `dark_theme` and `light_theme` so
  following the desktop switches between the user's chosen pair. "Change the
  theme" in `Ctrl+K` previews each theme live while moving through the list and
  restores the saved one on Escape.
* Files are read on a helper thread, and the page before stays until the new one
  is there, so nothing blinks. Pictures are unpacked there as well.
* **Saving never loses words.** A text counts as saved only once the new file is
  in its place. Before that, the file is compared with how it was last read or
  written (`write_text`), and once more when all of the new text is on the disk
  beside it (`platform::replace_file`), since that can take a while: when somebody
  else changed it, the user decides. A file that changed on disk replaces only a
  text that nobody touched here. When a text is saved over a file that is open
  with unsaved words, those become a new text.
* Words that are not saved are on the disk too, a second after the last letter,
  and every two seconds for somebody who never stops, in
  `~/.local/state/guoi/unsaved/` (`Recovery`). Each window has a folder there
  with a lock. The system lets go of the lock however the program ends, so the
  next start knows which texts to offer again. What is in its file already is not
  offered, and what it cannot read stays there.
* **Run starts nothing out of a folder before somebody has seen the command.**
  What was chosen is kept with the tabs of that folder in Guoi's own state
  folder, never in the project, so nothing from outside can put a command there.
* Every view a text ever gets has the same name. The window keeps the keyboard
  and the place in the text under it, also when the first save makes the text
  another language and so gives it a new view.
* The desktop decides what a window can do (`bamboo::window_abilities`). niri
  has no minimising, and it lets X11 programs fill the screen only as full
  screen. There the title bar has no button to minimise, and its square and a
  double click use full screen: no button does nothing.
* A new version is checked quietly against GitHub Releases after startup when
  `check_updates` is enabled (`src/window/release_info.*`, `update_install.*`,
  `updater.*`). When a newer release exists, an Update button appears in the
  title bar. Every download is restricted to Guoi's own HTTPS GitHub Release
  URLs and verified against `SHA256SUMS` before anything is unpacked or
  installed. Writable tarball installs swap Guoi's own files atomically and
  roll back on error; Arch and Debian packages upgrade through `pkexec` (or
  Guoi's terminal when no polkit agent is running), then restart cleanly once
  unsaved files are settled.
* A narrow window does without the less important parts of its bars, each as a
  whole: half a word at the edge helps nobody. `title_room` says what goes first
  at the top, `make_fit` in `status_bar.cpp` what goes first at the bottom. The
  tab in front stays in sight when it grows or its row gets shorter; only the
  wheel takes it away.
* What holds on to the window (`Ui&`) ends before the window does
  (`bamboo::before_window_ends`), and after it is off the screen: closing takes
  no time to look at.
* The program ends with `std::_Exit`, after the last settings are on the disk,
  what must be finished is (`platform::wait_for_the_unfinished`) and the language
  servers had a moment to leave (`lsp::wait_for_farewells`). A helper thread that
  is still reading ends with it. A plain `return` would take apart the lists it
  reads from first.

## The code on screen

* A place in a text is a line and a byte in it, or one number of bytes. How wide
  something is on the screen (a tab is several cells, an emoji two) is known
  only to `text/columns` and `editor/line`.
* What one sees is all there is. A sign without a shape, or one that turns the
  rest of a line around, could hide what code does ("Trojan Source"), so it takes
  a cell and has a picture: in the code, in the differences, in every name and
  row (`text::is_control`, `text::all_seen`). The terminal leaves out those that
  take no cell there, because programs count on that.
* The screen thinks in rows: the lines, minus the folded ones, plus the pieces
  of long lines that go on below. `editor/layout` is the only map between them.
* An undo step keeps the text before it and the text after it. Both share all
  that is the same, so a step is small, and undo is quick however much changed.
* Finding, and "Replace all" in a big text, run on a helper thread. The result
  belongs to the text they were given: when somebody typed meanwhile, it is
  thrown away and the work starts again.
* Only the part of a line that is seen is built. One line of a megabyte is as
  quick as any other.
* What somebody reads stays where it is. When the letters get bigger, a panel
  opens or parts are folded, the line of the caret keeps its place in the window,
  or the line at the top when the caret is not seen (`Pane::keep_place`).
* Where the text is scrolled to is settled before anything is drawn
  (`Screen::settle`). What came out only while drawing would show at the next
  drawing, and nobody asks for that one. The random test of the editor fails when
  the screen changes although nobody asked, and when the line somebody types in
  moves in the window.
* The mouse offers what it selects to every program, and the middle button pastes
  what was selected last, where it points, as in the terminal. What was copied
  stays as it is.
* The find bar and the cards (suggestions, help) are neighbours of the code, not
  inside it: a press inside the code takes the keyboard. Cards may hang over the
  edge of the code, so nothing around a `View` may clip. They never cover each
  other: a list finds its place first, what explains takes the room that is left
  (`editor/card_room`).

## Colours, folds and functions

* Every open file has a `Reader` (`src/syntax/reader.hpp`) that works in rounds
  on a helper thread: read the text, colour what is on the screen, find folds
  and functions, colour the rest. Edits that come in between wait for the next
  round. Until then colours, folds and functions move along with the text, and
  those that were removed are gone at once, so nothing flickers and `line()`
  never waits.
* When the first round takes longer than 25 ms, a guess is shown: only the part
  on the screen, read on its own. In files over 20,000 lines only the lines near
  the ones somebody looks at are coloured.
* Colours are answers to questions about the tree of the parser: first the
  questions the parser brings along, then ours in `languages/queries`. The later
  one wins, ours always win, and an inner piece wins over the one around it.
* Simple colours (`src/syntax/scanner.hpp`: comments, texts, numbers, keywords,
  and what a name says by itself) need no parser. They serve languages without
  one, files over 16 MB, a parser that is not done after 8 seconds of work, and
  every place in a file its parser could make nothing of
  (`src/syntax/unread.hpp`). Functions and types are then found by the word in
  front of them (`src/syntax/definitions.hpp`). A parser that was too slow gets
  another chance after 50 edits, then after 100, and so on: what made it slow may
  only have been a line that was not finished yet.
* A script in a page, or code in a README, is read by its own parser, three
  levels deep at most, or has simple colours when its language has none
  (`src/syntax/embedded.hpp`). The slots of a template, such as `{{ name }}`, are
  hidden from the parser of the file (`src/syntax/slots.hpp`).
* Parsers are C libraries by many people and run inside of Guoi. Each is an exact
  version with its SHA-256, shows a single name to the program, and is loaded
  when the first file of its language is opened. A text with a zero byte never
  reaches one: some do not come back from it.
* tree-sitter looks for the node around another one, and for its neighbours, from
  the top of the file each time. That is fine for one place. Asked about every
  node of a file that is nested very deep, it takes minutes: `Surroundings`
  (`src/syntax/tree.hpp`) remembers the way instead. Its search for patterns
  needs four times as long for twice the depth, so `new_cursor()` ends it 2,000
  levels down. What is deeper has simple colours, and its functions are not in
  the list.

## Suggestions while typing

* One word being typed is one `Session` (`src/complete/session.hpp`). It asks
  every source when the word begins, and after that only those that said there
  is more to tell. What is known after 80 ms is shown, the rest is added.
* Late answers never move the row somebody has read. The first row may still
  change in the first 0.12 s; after that, or once the arrows were used, the
  chosen row keeps its place and the others grow around it. Tab takes what is
  on the screen.
* The order (`better()` in `src/complete/ranking.cpp`): how well the letters
  fit, how close to the caret the word is used, then what the source says. A
  word that a server does not name at this place is a guess, so it stands below.
  Right after a dot, names such as `__class__` are left out until a letter is
  typed; Ctrl+Space shows them at once.
* The words of the open files are collected on a helper thread and remembered.
  Only those near the caret are read again for each word, because what stands
  close by is what one most often wants (`src/complete/words.hpp`).
* Servers and snippet files write snippets with choices, variables and places in
  places. `src/complete/snippet_text` brings them into the few forms the editor
  knows; what makes no sense stays as text.

## Smart help

That is the name on the screen for what language servers do. From the program to
the code on screen:

| Class | Job |
| --- | --- |
| `Conversation` | one running program: questions with a time limit, answers in any order |
| `Client` | one server at work: tells it what is typed, starts it again up to three times |
| `Servers` | all of a window: which server for which file, installing, the problems of all files |
| `Help` | one `editor::View`: cards, going to a place, renaming, formatting |

* A new user does not know that there is smart help. Who begins to write in a
  language whose server is missing, and could come with one click, reads one
  message about it (`src/window/invitation`): once for each language, one in a
  window at most. Everything else about it stands in the status bar.
* Messages are read on a helper thread, and what comes back is brought into
  Guoi's own types there. The window thread only gets finished things.
* A place in an answer belongs to the text the question was about, in the units
  the server chose (`src/lsp/positions.hpp`). Renaming and formatting are thrown
  away when somebody typed in the meantime.
* Problems come in two ways: servers send them, or want to be asked. Some do both
  and find the same mistake twice; it is shown once
  (`src/lsp/client_problems.cpp`).
* What a server writes is a stranger's text. It is read into passages of words
  and code; pictures and links are left out. A server may change files of the
  opened project only, and never make, move or delete one.
* Explanations are put in order for people: the line of code first
  (`code_first`), and Doxygen's `@param` in plain words (`doc_comment`).
* One server helps with all projects of its language in the open folder. Each is
  told to it as a folder of its own, with the packages of its own `.venv`
  (`src/lsp/client_projects.cpp`), or what one project imports would be an error
  in the next. A project begins at the outermost folder with a file such as
  `Cargo.toml`, so its parts are seen together; a part with a `.venv` of its own
  is a project too (`project_of` in `src/lsp/servers.cpp`).
* A server steps back while the computer is busy (`Command::nice`): reading a
  project must never slow down typing.
* A new server needs no code: it is an entry in `languages/servers.json`, see
  [LANGUAGES.md](LANGUAGES.md).

## Data

| What | Where |
| --- | --- |
| languages | `languages/languages.json` |
| language servers | `languages/servers.json` |
| colours, themes and sizes | `src/look/tokens.*`, `src/look/themes*` |
| versions of everything downloaded | `cmake/Versions.cmake` |
| the user's settings | `~/.config/guoi/settings.json` |
| what Guoi remembers, unsaved work | `~/.local/state/guoi/` |
| installed language servers | `~/.local/share/guoi/servers/` |
| folders whose own programs may run, for Git and for language servers | `~/.local/share/guoi/trusted_folders.json` |

## Git

Guoi runs the `git` program in two ways (`src/git/git_command.hpp`):

* **Looking** changes nothing and runs nothing that the folder brought along:
  no hooks, no file system monitor, no outside difference tools, no fetching,
  no filters from the folder's own settings except those of Git LFS. Opening a
  downloaded folder has to be safe. Looking takes no locks either, so it never
  gets in the way of a terminal. A folder whose settings send Git to files
  somewhere else (`core.worktree`) is not read at all, and names that lead out
  of the folder are left out of the list.
* **Telling** (commit, switch, push, pull) works as in a terminal, hooks
  included, one command at a time for each repository. When a repository's own
  files name programs that Git would start (hooks, or lines of its settings,
  `src/git/program_lines.cpp`), Guoi names them and asks before the first
  command there, once for each folder; the yes is the same one that smart help
  waits for (`src/settings/trust.hpp`). What Guoi cannot look at is a reason to
  ask too, and settings that Git cannot read start nothing at all. A branch
  that follows another one on the server, as one made from its `main` does, is
  not pushed onto it: Guoi offers to push it as a new branch.

A commit takes the files as they are on disk. When a chosen file has words that
were typed and not saved, Guoi asks whether to save them first. The end of a
merge goes in whole, because Git allows nothing else; changed files that have no
part in it can be left out. Going on with a rebase takes every file Git knows and
leaves new ones where they are. When a terminal picked several commits in one go
(`git cherry-pick`), the others follow the one that stopped. A file that still
has both versions in it is never committed.

Guoi never asks for a password and never shows one. When a server wants one
that Git does not have, the screen says which command to run once in the
terminal. Before a changed file is put back, a copy of it goes to the trash.

Giving up a merge throws typed lines away in Git, so Guoi looks for them first.
Git keeps in mind what it wrote itself before it stopped (`AUTO_MERGE`): what is
different from that was typed, and goes to the trash. Files that have no part in
the merge are left alone. `git stash pop` writes that note anew, with the typed
lines inside, so it only counts when it was written just before the mark of what
stopped (`MERGE_HEAD` and the like). Without it, every changed file is copied.

## Files and search

* Helper threads read every folder once and keep the names of all files, except
  the ones Git ignores. Finding a file and searching text both use that list.
* Every letter somebody types asks about all files again. A quick look at each
  name says how many points it could get at most, and only files that could
  still be among the best are compared letter by letter (`src/project/rank.cpp`).
* Finding a file and "Only in" take a path as it was copied: in full, or with
  `./` or `~/` in front (`pasted_path()`).
* What Git ignores comes from `.gitignore`, `.git/info/exclude` and the person's
  own list (`core.excludesFile`), read without starting Git for each file; a
  test compares the answers with `git check-ignore`. Where no `.gitignore` says
  anything, the usual heavy folders are left out (`src/project/rules.cpp`).
  Ignored files still show in the tree, fainter.
* The system tells Guoi what other programs change (inotify). Guoi takes half of
  the watches the system allows and never more than 20,000, because each one
  costs memory that cannot be swapped out. Folders on screen come first. What
  could not be watched, such as a network disk, is read again when the person
  comes back to the window.
* While the opened folder itself is gone, for example to be cloned again, the
  folder above it is watched, so the tree is back as soon as the folder is.
* A search leaves out files that are not text and files over 10 MB, and stops at
  50,000 matches. A pattern that takes too long in a file leaves out that file
  and names it, so one bad pattern never hangs Guoi.
* Replacing reads each closed file again and writes it only when the match is
  still the one on screen. Files that changed in between are left alone and
  named. Open files are changed in the editor, where it can be undone.
  `SearchView::when_replaced()` tells when all of it is done: whoever closes the
  folder before that would leave the old words in some of the files.
* The list of results follows the disk, and what somebody types or takes back in
  an open file: what changed is searched again by itself, after "Stop" only the
  files in the list. What was replaced stays out of the list until somebody asks
  again, also when the new words hold the old ones (`src/project/search_follow.cpp`).
  While everything is searched again because of a change, the list of before stays
  and can be used, also for replacing; that search begins again afterwards.

## The terminal

* libvterm, a small engine inside bamboui, understands what a program writes.
  Everything else is Guoi's own: bamboui's terminal view wakes sixty times a
  second as long as a shell is open, and reads the program on the window thread.
* Each program has a thread of its own, which reads what it writes and tells the
  window only when the last news were drawn. A program that writes without end
  slows down nobody but itself.
* Rows that left the screen, ten thousand at most, keep the colours the program
  asked for by name. They become real colours when they are drawn, so a new
  theme changes them too, and words can be read on any background.
* A new width breaks long lines anew. One that began above the screen comes back
  to it for that moment, or its two halves would stay apart (`Screen::resize`).
  Where lines need less room than before, older ones come down from above. Rows
  that were free before stay free: a screen somebody emptied stays empty.
* Not so the line with the caret while the program in front edits it itself, as a
  shell does at its prompt; the settings of the terminal tell which one does. It
  draws that line again and goes up by the rows it had before. Python's own editor
  writes each row by itself: the backslash in the last column is what tells that
  they are one line. The upper lines of a prompt of several lines are not known as
  such: they have to fit.
* Stopping a run asks everything it started to end, leaves alone what those
  start to clean up, and insists after five seconds or at the second press. The
  shell is paused first: it would go on with the rest of its line.
* Closing the tab of a shell ends what works in it, but not what `nohup` put in
  the background, as with any terminal.
* Programs get Ctrl with a letter, Alt and the F keys. Ctrl with Shift, with Tab
  or with a few signs means in a terminal what it means everywhere (`keys::find`).
  A command can also ask to work at a prompt (`Focus::prompt`): its key goes to
  a program only while that fills the terminal, as vim and nano do.
* Ctrl+S does not stop the output, as it does in other terminals: in an editor it
  is a habit, and only few know that Ctrl+Q would bring the terminal back.
* The mouse offers what it selects to every program, and the middle button pastes
  what was selected last (`bamboo/core/primary_selection.hpp`, the primary
  selection of X11). What was copied stays as it is. Several lines are pasted
  only after a question, whichever way they come.
* A shell that fails before anybody typed into it keeps its tab: its words are
  the only help there is. One that was used closes it, with any code.
* A sign that neither Inter nor Obel Mono has comes from the fonts of this
  computer, in the order `fc-match` gives (`src/look/fonts.hpp`).

## Rules for files and programs

* Saving writes a new file and swaps it with the old one. A file with two names,
  another owner or rights of its own has to stay the same file, so it is written
  over, and the new text stays in a file beside it until that is done: a full
  disk or a crash never takes a text away.
* Deleting moves to the trash. A file on another disk than the home folder goes
  to the trash at the top of that disk, as other programs do it.
* Other programs get their arguments as a list, never through a shell. The
  terminal and the Run button are the two places where a shell is the point.
* An app that the desktop starts does not know what the user added to `PATH` in
  the files of the shell. So Guoi asks the shell once at the start and looks for
  programs there too: for Run, Git hooks and language servers
  (`src/platform/shell.hpp`). Folders of `PATH` without their whole path, such as
  `.`, do not count: Guoi works in projects that can be a stranger's.
* What is pasted into the terminal are words, never orders: the codes of Ctrl+C,
  Escape and others are left out, and several lines are asked about first.
* What Guoi keeps for itself says which projects somebody works on, so only the
  user can read it (`platform::write_private_file`).
* Guoi checks GitHub Releases for new versions when `check_updates` is on (it
  can be turned off in Settings). Installing an update, installing a language
  server, push and pull run only after a click. Some programs report each start
  to their maker; those that smart help starts are told not to (`lsp::kNoReports`).
* A language server comes from Guoi's own folder or from `PATH`, never from the
  opened project. Downloads are exact versions with their SHA-256, checked
  before anything is unpacked (`languages/servers.json`, its fields are
  explained in `src/lsp/recipe.hpp`).
* A server that runs parts of a project, such as build scripts, starts only
  after one yes for that folder (`runs`). One that loads more by itself later,
  or writes into the project, says so before it is installed (`note`).

## Building and packing

GitHub builds and tests every push (`.github/workflows/build.yml`), once more
with a checker for memory and once with one for threads. All that reads what
strangers wrote (files, answers of servers and of Git, output of programs) also
gets it with spoiled bytes, thousands of times (`tests/support/bad_bytes.hpp`).

The finished app is then packed three times, and compiled only once: as an
archive, for Debian (`packaging/debian/`) and for Arch (`packaging/arch/`).
`packaging/try.sh` installs each package in a clean system and starts Guoi there.
A version puts the same three files on the Releases page (`release.yml`): change
the number in `CMakeLists.txt`, wait for a green build of `main`, then push a tag
with that number, such as `v0.2.0`. It is built from the sources alone, without
what earlier builds left on GitHub, so it takes longer than a push.

A change can be built and tested there before it is published. It goes along as
text (up to 60 KB), so no branch and no commit is made, and nothing is packed:

```sh
gh workflow run build.yml -f name=my-change -f from=$(git rev-parse origin/main) \
  -f change="$(git diff --binary origin/main | xz -9 | base64 -w0)"
```

What Guoi needs from a system stands in `packaging/debian/control` and
`packaging/arch/PKGBUILD`. Libraries that are opened while it runs, X11 and
Vulkan, have to be written there by hand: `ldd` does not show them.
