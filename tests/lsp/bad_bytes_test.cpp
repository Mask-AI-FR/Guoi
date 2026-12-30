#include "lsp/abilities.hpp"
#include "lsp/answers.hpp"
#include "lsp/doc_comment.hpp"
#include "lsp/known_file.hpp"
#include "lsp/passages.hpp"
#include "lsp/short_type.hpp"
#include "lsp/uri.hpp"
#include "lsp/watched_files.hpp"
#include "lsp/wire.hpp"
#include "support/bad_bytes.hpp"
#include "syntax/language.hpp"
#include "text/encoding.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <vector>

using namespace guoi;

TEST_CASE("whatever a server writes becomes messages or is dropped") {
    const test::BadBytes from{.examples = {"Content-Length: 17\r\n\r\n{\"jsonrpc\":\"2.0\"}Content-Length: 2\r\n\r\n{}",
                                           "Content-Type: application/vscode-jsonrpc; charset=utf-8\r\nContent-Length: 4\r\n\r\nnull"},
                              .pieces = {"Content-Length: ", "content-length:", "\r\n\r\n", "\r\n", "\n\n", "Content-Length: 99999999999999999999\r\n\r\n",
                                         "Content-Length: 1001\r\n\r\n", "Content-Length: -5\r\n\r\n", "Content-Length: 0\r\n\r\n"},
                              .rounds = 3000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        lsp::Unframer unframer(1000);
        std::size_t read = 0;
        for (std::size_t at = 0; at < bytes.size();) {
            const std::size_t size = 1 + chance() % (chance() % 2 == 0 ? 7 : 5000);
            unframer.take(bytes.substr(at, size), [&read](std::string_view body) {
                CHECK(body.size() <= 1000);
                read += body.size();
            });
            at += size;
        }
        CHECK(read <= bytes.size());
    });
}

TEST_CASE("an address of a file is a whole path, or nothing") {
    const test::BadBytes from{.examples = {"file:///home/a%20b/%C3%A9.py", "file://localhost/x", "file:/x/y", "FILE:///x%2Fy/../z", "https://a.example/b", "untitled:Untitled-1"},
                              .pieces = {"file://", "%", "%2", "%2f", "%00", "%zz", "%C3", "?", "#", "//"},
                              .rounds = 3000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance&) {
        const std::string path = lsp::path_of(bytes);
        if (path.empty()) return;
        CHECK(path.front() == '/');
        CHECK(path.find('\0') == std::string::npos);
        CHECK(lsp::path_of(lsp::uri_of(path)) == path);
    });
}

TEST_CASE("no pattern of a server for files keeps the app busy") {
    const test::BadBytes from{.examples = {"**/*.{ts,js}\nsrc/a.ts", "**/tsconfig.json\na/b/tsconfig.json", "[!a-c]?*/x\nd1/x", "{a,b,}{,}/**\na/c"},
                              .pieces = {"**/", "*", "{", "}", "{,}", "{a,", "[", "]", "[!", "-", ",", "?", "/"},
                              .rounds = 3000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance&) {
        const std::size_t cut = std::min(bytes.find('\n'), bytes.size());
        const std::string pattern(bytes.substr(0, cut)), path(bytes.substr(std::min(cut + 1, bytes.size()), 4000));
        (void)lsp::matches_glob(pattern, path);
        lsp::WatchedFiles files;
        files.add("a", json::Value::object({{"watchers", json::Value::array({json::Value::object({{"globPattern", pattern}})})}}));
        (void)files.wants("/home/" + path);
    });
}

TEST_CASE("any explanation can be read into a card") {
    const test::BadBytes from{
        .examples = {"# Title\n\nSome *words* and **more** with `code` and [a link](https://a.example \"t\").\n\n- one\n  - two\n    1. three\n\n```python\ndef a(b):\n    return b\n```\n\n"
                     "| a | b |\n|---|---|\n| 1 | 2 |\n\n> quoted\n\n***\n",
                     "```ts\nfunction total(orders: Order[]): number\n```\n*@param* `orders` \xE2\x80\x94 all\n\n@returns the sum {@link Order}\n",
                     "\\brief Adds.\n\\param[in] a the \\p a\n@code\nx = 1;\n@endcode\n<b>bold</b> <!-- c --> &amp; &#x41;", "Args:\n    a: one\n    b (int): two\n\nReturns:\n    x\n"},
        .pieces = {"*", "**", "_", "`", "```\n", "```python\n", "~~~\n", "[", "](", ")", "![", "<", ">", "<a href=\"x\">", "</a>", "|", "|---|\n", "- ", "  - ", "1. ", "> ", "# ", "\n\n", "&#",
                   "&amp;", "@param ", "\\param ", "{@link ", "[x]: y\n", "[^1]", "https://a.example/", "***"},
        .rounds = 800};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        constexpr std::array<const char*, 4> languages = {"python", "typescript", "cpp", "plaintext"};
        const syntax::Language& language = syntax::language_by_id(languages[chance() % languages.size()]);
        const std::string comment = lsp::readable_comment(std::string(bytes), language);
        (void)lsp::read_passages(bytes, language);
        (void)lsp::read_passages(comment, language);
        (void)lsp::type_in(bytes, bytes.substr(0, chance() % 12));
        (void)lsp::in_one_line(bytes);
        (void)lsp::first_code(bytes);
        CHECK(text::valid_utf8(lsp::shortened(text::cleaned(bytes), chance() % (bytes.size() + 2))));
    });
}

TEST_CASE("a problem found in an older text stays inside the new one") {
    const test::BadBytes from{.examples = {"def total(orders):\n    return sum(orders)\n", "\xC3\xA9t\xC3\xA9\n\n\xF0\x9F\x98\x80\n", "a"}, .pieces = {"\n", "\xF0\x9F\x98\x80", "x"}, .rounds = 1500};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        text::Text now = text::from_bytes(bytes).text;
        lsp::KnownFile file("/nowhere/a.py", "python", now);
        for (int round = 0; round < 4; ++round) {
            const std::size_t at = now.offset(now.position(chance() % (now.size() + 1)));
            const std::size_t end = now.offset(now.position(at + chance() % 40));
            auto [next, change] = now.apply({at, end - at, text::cleaned(bytes.substr(chance() % (bytes.size() + 1), 30))});
            now = next;
            (void)file.change(now, {change}, {});
        }
        const std::optional<int> versions[] = {{}, static_cast<int>(chance() % 7), -1};
        for (const std::optional<int> version : versions) {
            const lsp::KnownFile::Past past = file.past(version);
            const text::Position one = past.then.position(chance() % (past.then.size() + 1)), other = past.then.position(chance() % (past.then.size() + 1));
            const text::Range moved = lsp::moved({std::min(one, other), std::max(one, other)}, past, now);
            CHECK(moved.start <= moved.end);
            CHECK((moved.start.line >= 0 && moved.end.line < now.line_count()));
        }
    });
}
