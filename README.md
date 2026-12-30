# Guoi

A light desktop code editor for Linux: all kinds of code, suggestions while you type, a terminal, files, search and Git.
It is written in C++ and drawn with [bamboui](https://github.com/Scrakk-Team/bamboui), without a web browser inside.

**Guoi is being built right now.** The first version is not finished, and this code changes many times a day.

## Try it

GitHub builds and tests every change. Open the newest green run of
[Build](https://github.com/Mask-AI-FR/Guoi/actions/workflows/build.yml): the app is at the bottom of its page for three
days (you need to be signed in to GitHub). Unpack it and start `bin/guoi`.

It needs a 64-bit PC with Ubuntu 24.04 or a Linux of the same age or newer, a desktop with X11 or XWayland, and a
graphics card with a Vulkan driver.

## Build it

On Ubuntu 24.04:

```sh
sudo apt install g++-14 cmake ninja-build pkg-config git \
  libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev \
  libfreetype-dev libicu-dev libglib2.0-dev libpcre2-dev
CC=gcc-14 CXX=g++-14 cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
cmake --install build --prefix ~/.local
```

The first build takes a while: it also builds bamboui and more than 70 small language parsers. Everything it downloads has
an exact version and a fingerprint, in `cmake/Versions.cmake` and `cmake/ParserVersions.cmake`.

## Read more

- [How Guoi is cut into parts](docs/ARCHITECTURE.md)
- [How to add a language](docs/LANGUAGES.md)

## Licence

MIT, see [LICENSE](LICENSE). Guoi is made with the work of many others: see [NOTICE](NOTICE).
