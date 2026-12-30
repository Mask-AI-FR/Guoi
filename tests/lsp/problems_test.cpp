#include "lsp/problems_view.hpp"

#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "lsp/desk.hpp"
#include "lsp/problems_order.hpp"

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <tuple>
#include <vector>

using namespace guoi;
using namespace guoi::lsp;
using Level = editor::Mark::Level;

namespace {

editor::Mark mark(int line, Level level, const std::string& message) { return {.range = {{line, 0}, {line, 3}}, .level = level, .message = message, .source = "fake", .code = {}}; }

// Two languages: the server finds "wrong" in one, the other has none.
struct Shop {
    test::OwnFolder own;
    test::Variable data{"XDG_DATA_HOME", (own.path() / "data").string()};
    test::FakeServer fake;
    std::vector<Recipe> recipes;
    const syntax::Language& python = syntax::language_by_id("python");
    const syntax::Language& ruby = syntax::language_by_id("ruby");
    std::vector<Place> opened;
    std::unique_ptr<test::Stage> stage;
    std::unique_ptr<Servers> servers;
    std::unique_ptr<ProblemsView> view;

    explicit Shop(const std::string& mode = "good", int width = 260, int height = 420) {
        look::close_overlays();
        for (const auto& [id, language, program] : {std::tuple("fake", "python", fake.words(mode)), {"gone", "ruby", std::vector<std::string>{"no-such-server"}}}) {
            Recipe recipe;
            recipe.id = recipe.home = recipe.name = id;
            recipe.languages = {language};
            recipe.program = program;
            recipe.elsewhere = "Get it with: gem install something";
            recipes.push_back(recipe);
        }
        stage = std::make_unique<test::Stage>([this](bamboo::Ui& ui) {
            bamboo::Element out = bamboo::div().size_full().flex_col().bg(look::tokens().frame);
            if (view) out.child(bamboo::div().flex_col().grow().min_h(bamboo::px(0)).p(8).child(view->build(ui)));
            return out.child(look::overlays(ui));
        }, width, height);
        servers = std::make_unique<Servers>(own.path().string(), Servers::Hooks{[](const std::string&) { platform::repaint(); }, [] { platform::repaint(); }, {}}, &recipes);
        view = std::make_unique<ProblemsView>(*servers, own.path().string(), [this](const Place& place) { opened.push_back(place); });
        stage->draw();
    }
    ~Shop() {
        view.reset();
        servers.reset();
        stage.reset();
        platform::settle();
    }
    [[nodiscard]] std::string file(const std::string& name) const { return (own.path() / name).string(); }
    bool sees(const std::string& words) {
        return test::until(*stage, [&] { return stage->shows(words); });
    }
};

const auto kSkip = doctest::skip(!test::FakeServer::possible());

} // namespace

TEST_CASE("files with the worst problems come first, and hints are none") {
    const auto files = in_order({{"/a.py", {mark(9, Level::warning, "w9"), mark(1, Level::info, "i1"), mark(2, Level::warning, "w2")}},
                                 {"/b.py", {mark(5, Level::warning, "w5"), mark(7, Level::error, "e7"), mark(1, Level::error, "e1")}},
                                 {"/c.py", {mark(1, Level::hint, "h1")}},
                                 {"/d.py", {mark(3, Level::error, "e3")}}});
    REQUIRE(files.size() == 3);
    CHECK(files[0].path == "/b.py");
    CHECK((files[0].marks[0].message == "e1" && files[0].marks[1].message == "e7" && files[0].marks[2].message == "w5"));
    CHECK((files[0].errors == 2 && files[0].warnings == 1));
    CHECK(files[1].path == "/d.py");
    CHECK(files[2].path == "/a.py");
    CHECK((files[2].marks[0].message == "w2" && files[2].marks[2].message == "i1"));
    CHECK(counted_problems(1, 2) == "1 error, 2 warnings");
    CHECK(counted_problems(0, 1) == "1 warning");
}

TEST_CASE("one click on a problem opens its place, and its file folds" * kSkip) {
    Shop shop;
    if (!shop.stage->works()) return;
    CHECK(shop.stage->shows("Errors and warnings in your code show up here"));
    shop.view->show_language(&shop.python);
    shop.servers->opened(shop.file("a.py"), shop.python, text::Text("wrong\nfine\nwrong\n"));
    REQUIRE(shop.sees("2 errors"));
    CHECK(shop.view->count() == 2);
    REQUIRE(shop.stage->click("3")); // the line of the second one
    REQUIRE(shop.opened.size() == 1);
    CHECK(shop.opened[0].path == shop.file("a.py"));
    CHECK(shop.opened[0].range == text::Range{{2, 0}, {2, 5}});
    REQUIRE(shop.stage->click("a.py"));
    CHECK_FALSE(shop.stage->shows("bad"));
    CHECK(shop.stage->shows("2 errors"));
    CHECK(shop.view->count() == 2);
}

TEST_CASE("the list of problems works with the keyboard alone" * kSkip) {
    Shop shop;
    if (!shop.stage->works()) return;
    std::string many;
    for (int i = 0; i < 400; ++i) many += "wrong\n";
    shop.servers->opened(shop.file("a.py"), shop.python, text::Text(many));
    REQUIRE(shop.sees("400 errors"));
    shop.stage->press(keys::kTab);
    REQUIRE(shop.stage->keyboard() == "problems");
    shop.stage->press(keys::kDown);
    shop.stage->press(keys::kDown);
    shop.stage->press(keys::kEnter);
    REQUIRE(shop.opened.size() == 1);
    CHECK(shop.opened[0].range.start.line == 1);
    shop.stage->press(keys::kEnd);
    CHECK(shop.stage->shows("400"));
    shop.stage->press(keys::kEnter);
    REQUIRE(shop.opened.size() == 2);
    CHECK(shop.opened[1].range.start.line == 399);
    shop.stage->press(keys::kLeft); // to the file
    CHECK(shop.stage->shows("a.py"));
    shop.stage->press(keys::kLeft);
    CHECK_FALSE(shop.stage->shows("bad"));
    shop.stage->press(keys::kRight);
    CHECK(shop.stage->shows("bad"));
}

TEST_CASE("a list that was scrolled to its end is full again when most problems are gone" * kSkip) {
    Shop shop("wait", 260, 900); // it is asked again after a change
    if (!shop.stage->works()) return;
    std::string many;
    for (int i = 0; i < 400; ++i) many += "wrong\n";
    const text::Text before(many);
    shop.servers->opened(shop.file("a.py"), shop.python, before);
    REQUIRE(shop.sees("400 errors"));
    shop.stage->press(keys::kTab);
    shop.stage->press(keys::kEnd);
    REQUIRE(shop.stage->shows("400"));
    const auto [now, change] = before.apply({many.size() / 400 * 60, many.size(), ""});
    shop.servers->changed(shop.file("a.py"), now, {change});
    REQUIRE(shop.sees("60 errors"));
    CHECK(shop.stage->shows("60"));
    CHECK(shop.stage->shows("40")); // twenty rows above it, and in sight
    shop.stage->press(keys::kHome); // the next list in this window begins there
}

TEST_CASE("a long message can be read in a narrow list, and clicks still hit" * kSkip) {
    Shop shop("wordy");
    if (!shop.stage->works()) return;
    std::string some;
    for (int i = 0; i < 40; ++i) some += "wrong\n";
    shop.servers->opened(shop.file("a.py"), shop.python, text::Text(some));
    REQUIRE(shop.sees("40 errors"));
    const float apart = shop.stage->place_of("5").y - shop.stage->place_of("4").y;
    CHECK(apart > 2 * look::kRow); // three lines each
    REQUIRE(shop.stage->click("5"));
    REQUIRE(shop.opened.size() == 1);
    CHECK(shop.opened[0].range.start.line == 4);
    shop.stage->press(keys::kTab);
    shop.stage->press(keys::kEnd);
    CHECK(shop.stage->shows("40"));
    shop.stage->press(keys::kEnter);
    REQUIRE(shop.opened.size() == 2);
    CHECK(shop.opened[1].range.start.line == 39);
    shop.stage->press(keys::kPageUp);
    shop.stage->press(keys::kEnter);
    REQUIRE(shop.opened.size() == 3);
    CHECK((shop.opened[2].range.start.line > 25 && shop.opened[2].range.start.line < 38));
}

TEST_CASE("a message full of signs that nobody can see gets the lines their pictures need" * kSkip) {
    Shop shop("unseen");
    if (!shop.stage->works()) return;
    shop.servers->opened(shop.file("a.py"), shop.python, text::Text("wrong\nwrong\n"));
    REQUIRE(shop.sees("2 errors"));
    CHECK(shop.stage->place_of("2").y - shop.stage->place_of("1").y > look::kRow);
}

TEST_CASE("when nobody looks for problems in a language the list says so" * kSkip) {
    Shop shop;
    if (!shop.stage->works()) return;
    shop.servers->opened(shop.file("a.rb"), shop.ruby, text::Text("wrong"));
    shop.view->show_language(&shop.ruby);
    REQUIRE(shop.sees("There is no smart help for Ruby yet"));
    REQUIRE(shop.stage->click("How to get it"));
    CHECK(shop.stage->shows("Get it with: gem install something"));
    shop.stage->press(keys::kEscape);
    shop.servers->opened(shop.file("a.py"), shop.python, text::Text("wrong"));
    REQUIRE(shop.sees("1 error"));
    CHECK(shop.stage->shows("There is no smart help for Ruby yet")); // under the list of the others
    shop.view->show_language(&shop.python);
    shop.stage->draw();
    CHECK_FALSE(shop.stage->shows("There is no smart help"));
    shop.servers->set_enabled(false);
    CHECK(shop.sees("Smart help is turned off in the settings"));
}

TEST_CASE("pictures of the list of problems" * doctest::skip()) {
    for (const auto shade : {look::Shade::dark, look::Shade::light}) {
        look::choose(shade, look::Accent::green);
        Shop shop("wordy");
        REQUIRE(shop.stage->works());
        shop.view->show_language(&shop.ruby);
        shop.servers->opened(shop.file("a.rb"), shop.ruby, text::Text("x"));
        shop.servers->opened(shop.file("shop/prices.py"), shop.python, text::Text("wrong\nfine\nwrong\n"));
        shop.servers->opened(shop.file("basket.py"), shop.python, text::Text("a\nb\nc\nd\nwrong\n"));
        REQUIRE(shop.sees("3 errors"));
        shop.stage->press(keys::kTab);
        shop.stage->press(keys::kDown);
        shop.stage->save(std::string("pictures/problems-") + (shade == look::Shade::dark ? "dark" : "light") + ".png");
    }
    look::choose(look::Shade::dark, look::Accent::green);
}
