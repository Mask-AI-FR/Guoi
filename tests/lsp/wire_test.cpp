#include "lsp/positions.hpp"
#include "lsp/uri.hpp"
#include "lsp/wire.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace guoi;
using namespace guoi::lsp;

namespace {

std::vector<std::string> cut(Unframer& unframer, std::string_view bytes, std::size_t step) {
    std::vector<std::string> out;
    for (std::size_t at = 0; at < bytes.size(); at += step) {
        unframer.take(bytes.substr(at, step), [&out](std::string_view body) { out.emplace_back(body); });
    }
    return out;
}

} // namespace

TEST_CASE("messages arrive whole, however they were cut on the way") {
    const std::string bytes = framed("{\"a\":1}") + framed("") + framed("été");
    for (const std::size_t step : {1u, 2u, 7u, 1000u}) {
        CAPTURE(step);
        Unframer unframer;
        CHECK(cut(unframer, bytes, step) == std::vector<std::string>{"{\"a\":1}", "", "été"});
    }
}

TEST_CASE("nonsense between messages is dropped") {
    const std::string bytes = "Welcome to the server\n" + framed("one") + "Warning: Content-Length: soon\r\n\r\n" +
                              "Content-Type: x\r\ncontent-length:3\r\nMore: y\r\n\r\ntwo" + "\n\n" + "Content-Length: 5\n\nthree";
    for (const std::size_t step : {1u, 5u, 1000u}) {
        CAPTURE(step);
        Unframer unframer;
        CHECK(cut(unframer, bytes, step) == std::vector<std::string>{"one", "two", "three"});
    }
}

TEST_CASE("a message that is too big is dropped, the next one arrives") {
    Unframer unframer(10);
    CHECK(cut(unframer, framed(std::string(500, 'x')) + framed("small"), 64) == std::vector<std::string>{"small"});
    // More digits than a number can have.
    CHECK(cut(unframer, "Content-Length: 99999999999999999999999\r\n\r\n" + framed("next"), 64) == std::vector<std::string>{"next"});
}

TEST_CASE("a program that only prints does not fill the memory") {
    Unframer unframer;
    const std::string line(1000, '.');
    for (int i = 0; i < 1000; ++i) unframer.take(line, [](std::string_view) { FAIL("no message was sent"); });
    CHECK(cut(unframer, framed("late"), 1000) == std::vector<std::string>{"late"});
}

TEST_CASE("file names survive the way to a server and back") {
    for (const char* path : {"/home/me/a.py", "/tmp/my project/über #1.py", "/tmp/100%/a?b=c&d.ts", "/a:b/[id]/page.tsx"}) {
        CAPTURE(path);
        CHECK(path_of(uri_of(path)) == path);
    }
    CHECK(uri_of("/my project/é.py") == "file:///my%20project/%C3%A9.py");
    CHECK(path_of("file:///a%3Ab/c%2b") == "/a:b/c+");
    CHECK(path_of("file://localhost/etc/hosts") == "/etc/hosts");
}

TEST_CASE("only files of this computer have a path") {
    CHECK(path_of("https://example.org/a.py").empty());
    CHECK(path_of("file://other/share/a.py").empty());
    CHECK(path_of("file:///a%00b").empty());
    CHECK(path_of("untitled:1").empty());
    CHECK(path_of("file:///bad%zz%4") == "/bad%zz%4");
}

TEST_CASE("places are counted the way the server counts") {
    const text::Text text("a\né𝄞x\n"); // é: 2 bytes, 1 unit. 𝄞: 4 bytes, 2 units.
    Places wide(text, Units::utf16);
    CHECK(json::dump(wide.write(text::Position{1, 6})) == R"({"line":1,"character":3})");
    CHECK(wide.read(json::Value::object({{"line", 1}, {"character", 3}})) == text::Position{1, 6});
    Places bytes(text, Units::bytes);
    CHECK(json::dump(bytes.write(text::Position{1, 6})) == R"({"line":1,"character":6})");
    CHECK(bytes.read(json::Value::object({{"line", 1}, {"character", 6}})) == text::Position{1, 6});
}

TEST_CASE("a place outside the text is moved inside") {
    Places places(text::Text("one\ntwo"), Units::utf16);
    const auto at = [&places](std::int64_t line, std::int64_t character) {
        return places.read(json::Value::object({{"line", line}, {"character", character}}));
    };
    CHECK(at(0, 99999999999) == text::Position{0, 3});
    CHECK(at(99999999999, 0) == text::Position{1, 3});
    CHECK(at(-4, 2) == text::Position{0, 0});
    CHECK(at(1, -4) == text::Position{1, 0});
    CHECK(places.read(json::Value("nonsense")) == text::Position{0, 0});
    // The end before the start.
    CHECK(places.read_range(*json::parse(R"({"start":{"line":1,"character":2},"end":{"line":0,"character":0}})")) == text::Range{{1, 2}, {1, 2}});
}
