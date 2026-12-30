#include "keys/keys.hpp"
#include "support/bad_bytes.hpp"
#include "terminal/links.hpp"
#include "terminal/screen.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>

using namespace guoi;

namespace {

// What a person does meanwhile: another size, keys, the mouse, a paste.
void use(terminal::Screen& screen, test::Chance& chance) {
    const int row = static_cast<int>(chance() % 40), cell = static_cast<int>(chance() % 90);
    const std::int64_t follow = screen.first_row() + row;
    CHECK(screen.resize({static_cast<int>(chance() % 90), static_cast<int>(chance() % 40)}, follow) >= screen.first_row());
    (void)screen.key(chance() % 2 == 0 ? keys::kUp : keys::kEnter, static_cast<int>(chance() % 8));
    screen.sign(U'é', static_cast<int>(chance() % 8));
    screen.mouse_moved(row, cell, 0);
    screen.mouse_pressed(1 + static_cast<int>(chance() % 5), chance() % 2 == 0, 0);
    screen.paste("ls\n\x03");
    if (chance() % 8 == 0) screen.clear();
}

} // namespace

TEST_CASE("the output of a program can be anything") {
    const test::BadBytes from{
        .examples = {"\x1b[31mred\x1b[0m \x1b[1;4;38;2;10;20;30mwords\x1b[m\r\n\x1b[2J\x1b[H\x1b[10;20Hx\x1b[K", "\x1b]0;title\x07\x1b]8;;https://a.example\x1b\\link\x1b]8;;\x1b\\",
                     "\x1b[?1049h\x1b[?1000h\x1b[?2004h\x1b[5;10r\x1b[3S\x1b[2T\x1b[4L\x1b[3M\x1b[2@\x1b[2P\x1b[?1049l", "\x1b]11;?\x07\x1b[6n\x1b[c\x1bP$qm\x1b\\\x1b[>q",
                     "\xE6\xBC\xA2\xE5\xAD\x97 e\xCC\x81 \xF0\x9F\x98\x80\r\n\t\tx\x08\x08y\x1b#8\x1b(0lqk\x1b(B"},
        .pieces = {"\x1b[", "\x1b]", "\x1bP", "\x1b\\", "\x07", ";", "m", "H", "J", "K", "S", "T", "L", "M", "@", "P", "r", "h", "l", "?1049", "?2004", "?1000", "4;1;?", "52;c;",
                   "\r\n", "\x9b", "\x18", "99999", "\x1b[8;5;5t", "\x1b" "c"},
        .rounds = 1200};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        terminal::Screen screen({1 + static_cast<int>(chance() % 90), 1 + static_cast<int>(chance() % 40)}, 50);
        for (std::size_t at = 0; at < bytes.size();) { // in pieces, as a program sends them
            const std::size_t size = 1 + chance() % (chance() % 2 == 0 ? 7 : 5000);
            screen.feed(bytes.substr(at, size));
            at += size;
            if (chance() % 8 == 0) use(screen, chance);
        }
        const terminal::Caret caret = screen.caret();
        CHECK((caret.row >= screen.screen_row() && caret.row < screen.end_row() && caret.cell >= 0 && caret.cell < std::max(screen.size().columns, 1)));
        for (std::int64_t row = screen.first_row(); row < screen.end_row(); ++row) (void)screen.row(row);
        (void)screen.take_answers();
    });
}

TEST_CASE("a link in the output lies inside its line") {
    const test::BadBytes from{.examples = {"see https://a.example/b?c=d#e, (http://x.example) or src/a.cpp:12:3: error", "File \"/home/a b/x.py\", line 12", "at f (file:///x/y.js:1:2)",
                                           "a.rs:99999999999:1 --> ./b.go(12,3)"},
                              .pieces = {"https://", "http://", "file://", "javascript:", ":", ":12", ":12:3", "(", ")", "\"", "/", "./", "../", "~", "line ", ","},
                              .rounds = 3000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        const std::string_view line = bytes.substr(0, 3000);
        for (int times = 0; times < 5; ++times) {
            const auto found = terminal::link_in(line, chance() % (line.size() + 1));
            if (!found) continue;
            CHECK((found->from <= found->to && found->to <= line.size()));
            CHECK((found->link.address.empty() || found->link.address.starts_with("http")));
        }
    });
}
