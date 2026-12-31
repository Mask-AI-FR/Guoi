<h1 align="center">
  <img src="src/look/logo.svg" alt="" width="112" height="112"><br>
  Guoi
</h1>

<p align="center">
  <strong>A light, solid code editor for Linux.</strong><br>
  All kinds of code, suggestions while you type, a terminal, search and Git, in one window.
</p>

<p align="center">
  <a href="https://github.com/Mask-AI-FR/Guoi/actions/workflows/build.yml?query=branch%3Amain+event%3Apush"><img alt="Build" src="https://github.com/Mask-AI-FR/Guoi/actions/workflows/build.yml/badge.svg?branch=main&event=push"></a>
  <a href="LICENSE"><img alt="Licence: MIT" src="https://img.shields.io/badge/licence-MIT-4e7f2b"></a>
  <img alt="Runs on Linux, 64 bit" src="https://img.shields.io/badge/Linux-x64-0b6bc2?logo=linux&logoColor=white">
  <img alt="Written in C++20" src="https://img.shields.io/badge/C%2B%2B-20-0b6bc2?logo=cplusplus&logoColor=white">
  <a href="https://github.com/Scrakk-Team/bamboui"><img alt="Drawn with bamboui" src="https://img.shields.io/badge/drawn_with-bamboui-4e7f2b"></a>
</p>

<p align="center">
  <a href="#what-it-does">What it does</a> &nbsp;&nbsp;
  <a href="#all-kinds-of-code">Languages</a> &nbsp;&nbsp;
  <a href="#performance">Performance</a> &nbsp;&nbsp;
  <a href="#get-it">Get it</a> &nbsp;&nbsp;
  <a href="#shortcuts">Shortcuts</a> &nbsp;&nbsp;
  <a href="#build-it-yourself">Build it</a> &nbsp;&nbsp;
  <a href="docs/ARCHITECTURE.md">How it is made</a>
</p>

<p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/editor-dark.webp">
    <img src="docs/screenshots/editor-light.webp" width="100%" alt="Guoi with a small bakery project: the files on the left, Python code in the middle with a list of suggestions for item., and a terminal below in which four tests have passed">
  </picture>
</p>

Open a folder and start. Guoi is a single C++ program that your graphics card draws, with no web browser inside. It draws
nothing while nothing changes, so the rest of your computer stays quick.

> [!NOTE]
> **Guoi is new.** Download the newest release from [Get it](#get-it).

## What it does

### Find anything with one shortcut

<kbd>Ctrl</kbd> <kbd>K</kbd> finds files, text and commands. Type `:` first for a line, or `@` for a function.

<p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/find-dark.webp">
    <img src="docs/screenshots/find-light.webp" width="100%" alt="The find field with the letters ord, and below it orders.py, Order.kt, Order.swift and test_orders.py, each with its icon and its folder">
  </picture>
</p>

### See what you changed

Every change, line by line and down to the word. Tick the files, write one sentence, commit. Branches, push and pull are
in the same place.

<p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/changes-dark.webp">
    <img src="docs/screenshots/changes-light.webp" width="100%" alt="Two changed files with a commit message, and beside them the removed lines of prices.py in red and the new ones in green">
  </picture>
</p>

### Search the whole project

Results come while you type, and they follow what you edit. Replacing changes only what you see in the list.

<p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/search-dark.webp">
    <img src="docs/screenshots/search-light.webp" width="100%" alt="The word price found 19 times in 7 files, and one of the places opened in Order.swift">
  </picture>
</p>

### Sixteen themes, dark and light

Pick a theme in Settings, or press <kbd>Ctrl</kbd> <kbd>K</kbd> and type `Change the theme` to preview every theme live.
With desktop following on, choose one dark theme and one light theme and they take turns.

<p>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/themes-dark.webp">
    <img src="docs/screenshots/themes-light.webp" width="100%" alt="The settings page showing sixteen built-in themes: twelve dark and four light small window previews, with a switch to follow the desktop">
  </picture>
</p>

### And the rest

- **Suggestions while you type**, from your own words, from ready-made pieces, and from helpers that know your language.
- **Smart help.** Mistakes are underlined. <kbd>F12</kbd> goes to where something is defined, <kbd>F2</kbd> renames it
  everywhere. For the most used languages the helper (a language server) comes with one click.
- **A real terminal**, as many as you like, with your own shell. <kbd>Ctrl</kbd> and a click on a file in an error
  opens it at that line.
- **Run with one key.** <kbd>F5</kbd> starts your project. Guoi sees how: with npm, Cargo, Go, Make, Python and others.
  It shows you the command first.
- **Quick hands.** Many cursors, folding, moving lines, patterns in every search.
- **Nothing gets lost.** Words you did not save are kept on the disk and offered again, even after a crash. Deleted files
  go to the trash.
- **Sixteen built-in themes**, dark and light, with desktop following. Letters as big as you like, with <kbd>Ctrl</kbd> <kbd>+</kbd>.

## All kinds of code

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/screenshots/languages-dark.svg">
    <img src="docs/screenshots/languages-light.svg" alt="Python, JavaScript, TypeScript, React, Go, Rust, C, C++, C#, Java, Kotlin, Swift, PHP, Ruby, HTML, CSS, Vue, Svelte, Dart, Lua, Elixir, Haskell, Docker and SQL">
  </picture>
</p>

Guoi knows more than 200 kinds of files. More than 90 of them are read by a real parser
([tree-sitter](https://tree-sitter.github.io)), for exact colours, folding and the list of functions. Smart help comes with
one click for 39, from Python and TypeScript to Terraform and LaTeX, and works for 18 more when their language server is
on your computer.

Your language is missing? It is [one entry in a list](docs/LANGUAGES.md).

## Performance

Measured head-to-head against [Zed](https://zed.dev) `1.33.0` on Arch Linux (Wayland / niri, Intel Core i5-12600KF, NVIDIA GeForce RTX 4060), with clean isolated profiles, updates/telemetry/LSP disabled, warm shader and OS page cache, averaged over two interleaved runs per scenario (lower is better):

### Memory, startup and load

| Scenario | Metric | Guoi 0.1.1 | Zed 1.33.0 | Ratio |
| --- | --- | ---: | ---: | ---: |
| **Empty window** | Window mapped | **158 ms** | 269 ms | 1.7× faster |
| | Ready (CPU settled) | **282 ms** | 2,329 ms | 8.3× faster |
| | Settled memory (PSS) | **82.9 MiB** | 291.8 MiB | 3.5× less |
| | Startup CPU work | **79.8 ms** | 806.5 ms | 10.1× less |
| **Open folder** (Guoi repo, 1,020 files) | Window mapped | **177 ms** | 250 ms | 1.4× faster |
| | Ready (CPU settled) | **854 ms** | 2,199 ms | 2.6× faster |
| | Settled memory (PSS) | **86.5 MiB** | 296.4 MiB | 3.4× less |
| | Load CPU work | **101.2 ms** | 877.5 ms | 8.7× less |
| **5 MB C++ file** (154k lines, tree-sitter in both) | Window mapped | **173 ms** | 259 ms | 1.5× faster |
| | Ready (CPU settled) | **1,847 ms** | 2,573 ms | 1.4× faster |
| | Settled memory (PSS) | **263.7 MiB** | 644.6 MiB | 2.4× less |
| | Load CPU work | **1,616 ms** | 2,967 ms | 1.8× less |
| **35 MB C++ file** (1.07M lines)\* | Window mapped | **171 ms** | 250 ms | 1.5× faster |
| | Ready (CPU settled) | **830 ms** | 5,691 ms | 6.9× faster |
| | Settled memory (PSS) | **144.6 MiB** | 1,477.5 MiB | 10.2× less |
| | Load CPU work | **691 ms** | 7,123 ms | 10.3× less |

### System footprint and trade-offs

| Metric | Guoi 0.1.1 | Zed 1.33.0 |
| --- | ---: | ---: |
| Main executable / total install | **9.0 MiB** / **174 MiB** | 239 MiB / 247 MiB |
| GPU VRAM (Vulkan, RTX 4060) | 56 MiB | 56 MiB |
| Processes / settled threads | **1** / **12–13** | 2 / 46–88 |
| Open file descriptors | **61–65** | 182–186 |
| Idle CPU — empty / folder | **0.15%** / **0.13%** | 0.68% / 0.19% |
| Idle CPU — 5 MB / 35 MB file open | 0.76% / 0.94% | **0.49%** / **0.36%** |
| Clean close — empty / folder / 35 MB | **123–124 ms** | 273–321 ms |
| Clean close — 5 MB C++ file (AST) | 1,174 ms | **350 ms** |

\* **Note on files over 16 MiB:** Guoi intentionally switches from tree-sitter to its fast lexical scanner above 16 MiB so very large files stay responsive and light; Zed runs full tree-sitter AST highlighting across all 1.07M lines of the 35 MB file.

<details>
<summary>How it was measured</summary>
<br>

- **Isolation:** Each run used fresh temporary `XDG_CONFIG_HOME`, `XDG_DATA_HOME`, `XDG_STATE_HOME`, and `XDG_CACHE_HOME` directories (plus `--user-data-dir` for Zed), seeded only with warmed GPU shader caches after an untimed warmup pass. Update checks, telemetry, and language servers were disabled in both editors.
- **Window mapped:** Elapsed monotonic time from process launch until the compositor (`niri msg -j event-stream`) reported `WindowOpenedOrChanged`.
- **Ready (CPU settled):** First timestamp where total process-tree CPU usage stayed below 2% for 400 ms with no subsequent burst.
- **Memory & GPU:** Total process-tree Proportional Set Size (`Pss + SwapPss` from `/proc/<pid>/smaps_rollup`, summing main and child processes) after settling; per-PID VRAM from `nvidia-smi -q -d PIDS`.
- **CPU work & idle CPU:** Summed across all threads in the process tree from `/proc/<pid>/task/*/schedstat` (nanosecond resolution); idle CPU measured over a 4-second quiet window after settling.

</details>

## Get it

Download the file for your Linux from the [newest version](https://github.com/Mask-AI-FR/Guoi/releases/latest), open a
terminal in that folder, and install:

| Your Linux | Download | Install |
| --- | --- | --- |
| Arch | the `.pkg.tar.zst` file | `sudo pacman -U guoi-*.pkg.tar.zst` |
| Debian 13, Ubuntu 24.04, or newer | the `.deb` file | `sudo apt install ./guoi_*.deb` |
| Any other | the `.tar.gz` file | nothing to install: unpack it and start `bin/guoi` |

To be sure that a download is whole, take `SHA256SUMS` too and run `sha256sum --check --ignore-missing SHA256SUMS`.

It runs on a 64-bit PC with Ubuntu 24.04, or a Linux of the same age or newer. It needs a graphics card with a Vulkan
driver, and a desktop with X11 or XWayland.

You want the newest changes before the next version? GitHub builds the app after every change, and gives it out only when
all tests pass. The same three files are at the bottom of the page of each
[green build](https://github.com/Mask-AI-FR/Guoi/actions/workflows/build.yml?query=branch%3Amain+event%3Apush+is%3Asuccess),
for three days. You need to be signed in to GitHub.

## Shortcuts

<table>
  <tr><td>Find anything</td><td><kbd>Ctrl</kbd> <kbd>K</kbd></td><td>Show or hide the terminal</td><td><kbd>Ctrl</kbd> <kbd>J</kbd></td></tr>
  <tr><td>Find a command</td><td><kbd>Ctrl</kbd> <kbd>Shift</kbd> <kbd>P</kbd></td><td>Run, and stop</td><td><kbd>F5</kbd>, <kbd>Shift</kbd> <kbd>F5</kbd></td></tr>
  <tr><td>Search in all files</td><td><kbd>Ctrl</kbd> <kbd>Shift</kbd> <kbd>F</kbd></td><td>See the changes</td><td><kbd>Ctrl</kbd> <kbd>Shift</kbd> <kbd>G</kbd></td></tr>
  <tr><td>Go to definition</td><td><kbd>F12</kbd></td><td>Rename everywhere</td><td><kbd>F2</kbd></td></tr>
  <tr><td>Go back</td><td><kbd>Alt</kbd> <kbd>Left</kbd></td><td>Select the next same word</td><td><kbd>Ctrl</kbd> <kbd>D</kbd></td></tr>
  <tr><td>Comment lines</td><td><kbd>Ctrl</kbd> <kbd>/</kbd></td><td>Move lines</td><td><kbd>Alt</kbd> <kbd>Up</kbd>, <kbd>Alt</kbd> <kbd>Down</kbd></td></tr>
  <tr><td>Show the files</td><td><kbd>Ctrl</kbd> <kbd>Shift</kbd> <kbd>E</kbd></td><td>Settings</td><td><kbd>Ctrl</kbd> <kbd>,</kbd></td></tr>
</table>

<kbd>F1</kbd> lists all of them, and every one can be changed in the settings.

## Your code stays with you

- No account, and nothing is reported to anybody. Guoi checks GitHub Releases for new versions (you can turn this off in
  Settings), and goes online otherwise only when you click: to update Guoi, to install smart help, to push and to pull.
  A helper that would load more by itself says so before you install it.
- Opening a folder runs nothing that is inside it.
- Guoi never asks for a password and never shows one.

## Build it yourself

<details>
<summary>On Ubuntu 24.04</summary>
<br>

```sh
sudo apt install g++-14 cmake ninja-build pkg-config git \
  libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev \
  libfreetype-dev libicu-dev libglib2.0-dev libpcre2-dev
CC=gcc-14 CXX=g++-14 cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix ~/.local
```

The first build takes a while: it also builds bamboui and more than 80 small language parsers. Everything it downloads has
an exact version and a fingerprint, in `cmake/Versions.cmake` and `cmake/ParserVersions.cmake`.

</details>

Want to change something? Read [how Guoi is made](docs/ARCHITECTURE.md) and [how to add a language](docs/LANGUAGES.md).

## Licence

MIT, see [LICENSE](LICENSE). Guoi stands on the work of many others: bamboui draws it, tree-sitter reads the code, and the
file icons are from [Material Icon Theme](https://github.com/material-extensions/vscode-material-icon-theme). All of them
are named in [NOTICE](NOTICE).
