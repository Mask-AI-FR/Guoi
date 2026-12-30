// Letters that are put together from several keys: accents and other scripts.
#include "editor/hands.hpp"

#include <bamboo/ime/ImeService.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <string>

using bamboo::ime::ImeEvent;
using guoi::test::Hands;

namespace {

struct Composer : Hands {
    explicit Composer(std::string_view marked) : Hands(marked) {
        ui.input_method = &service;
        service.focus_client("test/code");
        build();
    }
    void compose(const std::string& letters, int caret) {
        bamboo::ime::ImePreedit word;
        word.text = letters;
        word.cursor = static_cast<std::uint32_t>(caret);
        service.dispatch_event(ImeEvent::preedit_update(word));
        build();
    }
    void finish(std::string_view letters) {
        service.dispatch_event(ImeEvent::preedit_clear());
        const auto commit = code().ime_state->on_commit;
        commit(letters);
        build();
    }
    bool shows_row(std::string_view row) {
        const std::vector<std::string> all = written();
        return std::find(all.begin(), all.end(), row) != all.end();
    }

    bamboo::ime::ImeService service;
};

} // namespace

TEST_CASE("letters that are not finished are shown at the caret, but are not in the text yet") {
    Composer hands("one ¦two\nthree");
    hands.compose("ka", 2);
    CHECK(hands.shows_row("one katwo"));
    CHECK(hands.shows() == "one ¦two\nthree");
    CHECK_FALSE(hands.document.unsaved());
    hands.compose("か", 3);
    CHECK(hands.shows_row("one かtwo"));
    hands.finish("か");
    CHECK(hands.shows() == "one か¦two\nthree");
    hands.run("undo");
    CHECK(hands.shows() == "one ¦two\nthree");
}

TEST_CASE("an input method can read the line and take back letters before the caret") {
    Composer hands("été ¦là");
    std::string text;
    std::uint32_t cursor = 0;
    std::uint32_t anchor = 0;
    const auto around = hands.code().ime_state->on_surrounding_text;
    REQUIRE(around(text, cursor, anchor));
    CHECK(text == "été là");
    CHECK(cursor == 6); // bytes
    CHECK(anchor == 6);
    const auto remove = hands.code().ime_state->on_delete_surrounding;
    CHECK(remove(-3, 2)); // letters, not bytes
    hands.build();
    CHECK(hands.shows() == "é ¦là");
    CHECK_FALSE(remove(0, 0));
    CHECK_FALSE(remove(90, 5));
}

TEST_CASE("the list of an input method opens at the caret") {
    Composer hands("one\ntwo¦");
    float x = 0, y = 0, w = 0, h = 0;
    const auto where = hands.code().ime_state->on_cursor_rect;
    REQUIRE(where(x, y, w, h));
    const auto [letter, middle] = hands.pixel({1, 3});
    CHECK(x == doctest::Approx(letter - 1));
    CHECK(y < middle);
    CHECK(y + h > middle);
}
