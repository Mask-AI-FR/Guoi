// The list as somebody sees it: the code, the list over it, keys and pointer.
#include "complete/completer.hpp"

#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "support/stage.hpp"

#include <doctest/doctest.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace guoi;
using namespace guoi::complete;

namespace {

struct Prices final : Source {
    int count;
    std::vector<std::string> asked; // the names it had to tell the type of
    explicit Prices(int n) : count(n) {}
    void complete_item(const Item& item, std::function<void(Item)> answer) override {
        asked.push_back(item.label);
        Item full = item;
        full.detail = "type" + item.label.substr(item.label.size() - 2);
        answer(std::move(full));
    }
    void ask(const Question&, std::function<void(Answer)> answer) override {
        Answer out;
        for (int i = 1; i <= count; ++i) {
            Item item;
            item.label = "price_" + std::to_string(100 + i);
            item.about = "Price number " + std::to_string(i) + ".";
            item.kind = ItemKind::function;
            out.items.push_back(std::move(item));
        }
        answer(std::move(out));
    }
};

// Tells a part of what it knows after some time, as a busy server does.
struct Busy final : Source {
    float needs = 0;
    std::map<std::string, std::vector<std::string>> knows; // by the letters typed so far
    void ask(const Question& question, std::function<void(Answer)> answer) override {
        Answer out;
        out.partial = true;
        for (const std::string& name : knows[question.word]) {
            Item item;
            item.label = name;
            item.insert = name + "($1)";
            item.snippet = true;
            item.kind = ItemKind::function;
            out.items.push_back(std::move(item));
        }
        platform::after(needs, [answer = std::move(answer), out = std::move(out)] { answer(out); });
    }
};

struct Desk {
    const syntax::Language& language = syntax::language_by_id("python");
    editor::Document document;
    syntax::Syntax syntax{language, [] { platform::repaint(); }};
    editor::View view{"code", document, syntax};
    Completer completer{view, document, language, "/made/up.py"};
    std::shared_ptr<Prices> prices;
    std::unique_ptr<test::Stage> stage;

    explicit Desk(int names, const std::string& text = {}) : document(text::Text(text)), prices(std::make_shared<Prices>(names)) {
        look::close_overlays();
        syntax.reset(document.text());
        completer.add(prices);
        document.listen([this](const text::Text& now, const std::vector<text::Change>& changes) { syntax.changed(now, changes); });
        view.before_key = [this](int key, int mods) { return completer.before_key(key, mods); };
        view.on_typed = [this](std::string_view typed) { completer.on_typed(typed); };
        view.on_moved = [this] { completer.on_moved(); };
        stage = std::make_unique<test::Stage>([this](bamboo::Ui& ui) {
            bamboo::Element out = bamboo::div().size_full().flex_col().bg(look::tokens().slab);
            return out.child(view.build(ui)).child(look::overlays(ui));
        });
        view.focus();
        stage->draw();
    }
    ~Desk() {
        stage.reset();
        platform::settle();
    }
    void type(const std::string& letters) {
        for (const char letter : letters) stage->type(std::string(1, letter));
        stage->wait(0.3f);
    }
    [[nodiscard]] std::string text() const { return document.text().slice(0, document.text().size()); }
};

} // namespace

TEST_CASE("a click takes a row and leaves the keyboard in the code") {
    Desk desk(3);
    if (!desk.stage->works()) return;
    desk.type("pri");
    REQUIRE(desk.completer.is_open());
    REQUIRE(desk.stage->click("price_102"));
    CHECK(desk.text() == "price_102");
    CHECK_FALSE(desk.completer.is_open());
    desk.type("x");
    CHECK(desk.text() == "price_102x");
}

TEST_CASE("eight rows are shown, the arrows reach the others") {
    Desk desk(20);
    if (!desk.stage->works()) return;
    desk.type("pri");
    CHECK(desk.stage->shows("price_108"));
    CHECK(desk.stage->shows("Price number 1.")); // about the chosen one, at the bottom
    CHECK(desk.stage->shows("Tab"));
    for (int i = 0; i < 11; ++i) desk.stage->press(keys::kDown);
    desk.stage->wait(0.3f);
    CHECK(desk.stage->shows("Price number 12."));
    desk.stage->press(keys::kEnter);
    CHECK(desk.text() == "price_112");
}

TEST_CASE("every row in sight shows its type, and no other one is asked for") {
    Desk desk(20);
    if (!desk.stage->works()) return;
    desk.type("pri");
    desk.stage->wait(0.3f);
    CHECK(desk.stage->shows("type01"));
    CHECK(desk.stage->shows("type08"));
    CHECK(desk.prices->asked.size() == 8);
    for (int i = 0; i < 11; ++i) desk.stage->press(keys::kDown);
    desk.stage->wait(0.3f);
    CHECK(desk.stage->shows("type12"));
    CHECK(desk.prices->asked.size() == 12);
}

TEST_CASE("the names stand right under the word, and go above it at the end of the window") {
    Desk desk(4, "x = 1\ny = ");
    if (!desk.stage->works()) return;
    desk.view.select({{1, 4}, {1, 4}});
    desk.type("pri");
    const bamboo::Rect word = desk.stage->place_of("y = pri");
    const bamboo::Rect row = desk.stage->place_of("price_101");
    REQUIRE((word.w > 0 && row.w > 0));
    CHECK(row.y > word.y);
    CHECK(row.x == doctest::Approx(word.x + 4 * word.w / 7).epsilon(0.01));
    desk.stage->resize(900, 160);
    CHECK(desk.stage->place_of("price_101").y < desk.stage->place_of("y = pri").y);
}

TEST_CASE("a better row takes the first place only while the list is new to the eye") {
    for (const bool soon : {true, false}) {
        CAPTURE(soon);
        Desk desk(0);
        if (!desk.stage->works()) return;
        const auto busy = std::make_shared<Busy>();
        busy->needs = soon ? 0.05f : 0.25f;
        busy->knows = {{"q", {"quarterly"}}, {"qu", {"quarter", "quarterly"}}};
        desk.completer.add(busy);
        desk.type("q");
        desk.stage->wait(1);
        REQUIRE(desk.stage->shows("quarterly"));
        desk.stage->type("u");
        desk.stage->wait(1);
        REQUIRE(desk.stage->shows("quarter"));
        desk.stage->press(keys::kTab);
        CHECK(desk.text() == (soon ? "quarter()" : "quarterly()"));
    }
}

TEST_CASE("the chosen row stays chosen when the server names the same in another order") {
    Desk desk(0);
    if (!desk.stage->works()) return;
    const auto busy = std::make_shared<Busy>();
    busy->needs = 0.25f;
    busy->knows = {{"q", {"quarterly", "quit", "quota"}}, {"qu", {"quota", "quarterly", "quit"}}};
    desk.completer.add(busy);
    desk.type("q");
    desk.stage->wait(1);
    desk.stage->press(keys::kDown); // from "quarterly" to "quit"
    desk.stage->type("u");
    desk.stage->wait(1);
    desk.stage->press(keys::kTab);
    CHECK(desk.text() == "quit()");
}

TEST_CASE("a word of the file is first while the server thinks, and becomes its function then") {
    Desk desk(0, "quarter = 3\n");
    if (!desk.stage->works()) return;
    const auto busy = std::make_shared<Busy>();
    busy->needs = 0.25f;
    busy->knows = {{"q", {"quarterly"}}, {"qu", {"quarterly", "quarter"}}};
    desk.completer.add(busy);
    desk.view.select({{1, 0}, {1, 0}});
    desk.type("q");
    desk.stage->wait(1);
    desk.stage->type("u");
    desk.stage->wait(1);
    desk.stage->press(keys::kTab);
    CHECK(desk.text() == "quarter = 3\nquarter()");
}

TEST_CASE("two names that differ by a sign nobody can see do not look the same") {
    Desk desk(0);
    if (!desk.stage->works()) return;
    const auto busy = std::make_shared<Busy>();
    busy->knows = {{"q", {"quarter", "quar\u200Bter"}}};
    desk.completer.add(busy);
    desk.type("q");
    CHECK(desk.stage->shows("quarter"));
    CHECK(desk.stage->shows("quar\uFFFDter"));
}

TEST_CASE("an open list rests when nobody touches it") {
    Desk desk(20);
    if (!desk.stage->works()) return;
    desk.type("pri");
    desk.stage->wait(2);
    const int builds = desk.stage->builds();
    desk.stage->wait(10);
    CHECK(desk.stage->builds() == builds);
}
