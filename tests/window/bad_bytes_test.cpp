#include "support/bad_bytes.hpp"
#include "text/encoding.hpp"
#include "window/note_folder.hpp"

#include <doctest/doctest.h>

using namespace guoi;

TEST_CASE("a spoiled unsaved text is left alone, or comes back as good text") {
    const test::BadBytes from{.examples = {"{\"path\":\"/p/a b.py\",\"title\":\"\",\"encoding\":0,\"crlf\":true,\"stamp\":\"18000000000000000000\"}\none\ntwo\n",
                                           "{\"path\":\"\",\"title\":\"New text\",\"encoding\":4,\"crlf\":false,\"stamp\":\"0\"}\nt\xC3\xA9xt"},
                              .pieces = {"\"encoding\":", "\"path\":", "\"stamp\":", "null", "{", "}", "\"", "\n", ","},
                              .rounds = 2000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance&) {
        const auto note = window::note_from_bytes(bytes);
        if (!note) return;
        CHECK(text::valid_utf8(note->text.str()));
        const auto again = window::note_from_bytes(window::note_to_bytes(*note));
        REQUIRE(again);
        CHECK(again->text.str() == note->text.str());
        CHECK(again->path == note->path);
        CHECK(again->stamp == note->stamp);
    });
}
