#include "terminal/real_programs.hpp"

#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "support/stage.hpp"
#include "terminal/view.hpp"

#include <bamboo/core/primary_selection.hpp>
#include <doctest/doctest.h>

#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

using namespace guoi;
using terminal::Pane;

namespace {

// One terminal that runs one command, with the mouse on its cells.
struct Shown {
    const test::Home home{"view-test"};
    float font_size = 12.5f;
    int changes = 0;
    std::vector<std::tuple<std::string, int, int>> opened;
    std::shared_ptr<Pane> pane;
    std::unique_ptr<test::Stage> stage;

    explicit Shown(const std::string& command) {
        look::close_overlays();
        pane = std::make_shared<Pane>(1, home.shop(), command,
                                      Pane::Hooks{[this](const std::string& path, int line, int column) { opened.emplace_back(path, line, column); },
                                                  [this] { ++changes; platform::repaint(); }, {}, {}, {}});
        pane->wants_focus = true;
        stage = std::make_unique<test::Stage>([this](bamboo::Ui& ui) {
            return bamboo::div().flex_col().size_full().child(build_view(*pane, ui, font_size)).child(look::overlays(ui));
        });
    }
    ~Shown() { pane.reset(); }

    bool soon(const std::function<bool()>& check) {
        return test::soon([&] {
            stage->wait(0.05f);
            stage->draw();
            return check();
        });
    }
    bool shows(const std::string& words) {
        return soon([&] { return stage->shows(words); });
    }
    bool says(const std::string& words) {
        return soon([&] { return test::wrote(stage->words(), words); });
    }
    [[nodiscard]] float x(int cell) const { return pane->area.x + pane->x_of(cell) + 1; }
    [[nodiscard]] float y(int row) const { return pane->area.y + pane->y_of(row, 0) + pane->sizes.row / 2; }
    void press(int row, int cell) const { stage->hold_pointer(x(cell), y(row)); }
    void drag(int row, int cell) const { stage->drag_pointer(x(cell), y(row)); }
    void click(int row, int cell) const {
        press(row, cell);
        stage->release_pointer();
    }
    std::string copied() const {
        stage->press('C', keys::kCtrl | keys::kShift);
        return stage->clipboard();
    }
};

#define NEEDS_A_SCREEN(view) \
    if (!(view).stage->works()) return

const std::string kStays = "; while :; do sleep 0.05; done";

} // namespace

TEST_CASE("the mouse selects, and Ctrl Shift C copies") {
    Shown view("printf 'one two\\nthree four\\nfive\\n'" + kStays);
    NEEDS_A_SCREEN(view);
    REQUIRE(view.says("five")); // row 0 is the command itself
    view.press(1, 4);
    view.drag(2, 5);
    view.stage->release_pointer();
    CHECK(view.copied() == "two\nthree");
    view.stage->hold_keys(keys::kShift);
    view.click(3, 4);
    view.stage->hold_keys(0);
    CHECK(view.copied() == "two\nthree four\nfive");
    view.click(3, 1);
    CHECK(view.pane->selection.empty());
}

TEST_CASE("two clicks take a word and three take the line") {
    Shown view("echo 'price of a_loaf: 3 euros'" + kStays);
    NEEDS_A_SCREEN(view);
    REQUIRE(view.says("price of a_loaf: 3 euros"));
    view.click(1, 11);
    view.click(1, 11);
    CHECK(view.copied() == "a_loaf");
    view.click(1, 11);
    CHECK(view.copied() == "price of a_loaf: 3 euros");
}

TEST_CASE("several lines are pasted only after a question") {
    Shown view("cat -v");
    NEEDS_A_SCREEN(view);
    REQUIRE(view.shows("$ cat -v"));
    const auto paste = [&](const std::string& text) {
        view.pane->ui->set_clipboard_text(text);
        view.stage->press('V', keys::kCtrl | keys::kShift);
    };
    paste("one line\n"); // its break is left out: Enter is for the user
    CHECK(view.shows("one line"));
    CHECK_FALSE(view.stage->shows("Paste 1 lines?"));
    view.stage->press(keys::kEnter);

    paste("first\nsecond\nthird");
    CHECK(view.stage->shows("Paste 3 lines?"));
    CHECK(view.stage->shows("first"));
    REQUIRE(view.stage->click("Cancel"));
    CHECK(view.soon([&] { return view.pane->has_focus; }));
    CHECK_FALSE(view.stage->shows("third"));

    paste("first\rsecond "); // the Enter key sends \r: this is a second line, too
    CHECK(view.stage->shows("Paste 2 lines?"));
    REQUIRE(view.stage->click("Cancel"));

    paste("first\nsecond\nthird");
    REQUIRE(view.stage->click("Paste"));
    CHECK(view.shows("third"));
    CHECK(view.soon([&] { return view.pane->has_focus; }));
}

TEST_CASE("the middle button pastes what was selected last, here or in another program") {
    bamboo::set_primary_selection("");
    Shown view("echo 'two loaves'; cat -v");
    NEEDS_A_SCREEN(view);
    REQUIRE(view.says("two loaves"));
    view.pane->ui->set_clipboard_text("copied before");
    CHECK(view.stage->middle_click(view.x(2), view.y(1)));
    view.click(1, 5);
    view.click(1, 5);
    CHECK(bamboo::primary_selection() == "loaves");
    CHECK(view.stage->clipboard() == "copied before");
    CHECK(view.stage->middle_click(view.x(20), view.y(3)));
    CHECK(view.says("loaves"));

    bamboo::set_primary_selection(" and rolls");
    CHECK(view.stage->middle_click(view.x(2), view.y(1)));
    CHECK(view.says("loaves and rolls"));
    view.click(1, 9); // one click selects nothing, so nothing is forgotten either
    CHECK(bamboo::primary_selection() == " and rolls");

    bamboo::set_primary_selection("first\nsecond\n");
    CHECK(view.stage->middle_click(view.x(2), view.y(1)));
    CHECK(view.stage->shows("Paste 2 lines?"));
    CHECK(view.stage->click("Cancel"));
}

TEST_CASE("a program that listens to the mouse gets the middle button, and with Shift Guoi does") {
    bamboo::set_primary_selection("loaves");
    Shown view("printf '\\033[?1000h\\033[?1006h'; cat -v");
    NEEDS_A_SCREEN(view);
    REQUIRE(view.soon([&] { return terminal::Session::Turn(*view.pane->session)->wants_mouse(); }));
    CHECK(view.stage->middle_click(view.x(4), view.y(2)));
    CHECK(view.shows("^[[<1;5;3M^[[<1;5;3m"));
    CHECK_FALSE(view.stage->shows("loaves"));
    view.stage->hold_keys(keys::kShift);
    CHECK(view.stage->middle_click(view.x(4), view.y(2)));
    CHECK(view.shows("loaves"));
}

TEST_CASE("the wheel goes back, and typing comes to the end again") {
    Shown view("seq 1 200; cat -v");
    NEEDS_A_SCREEN(view);
    REQUIRE(view.says("200"));
    CHECK_FALSE(view.stage->shows("120"));
    for (int i = 0; i < 20; ++i) CHECK(view.stage->wheel(200, 200, 1));
    CHECK(view.stage->shows("120"));
    CHECK_FALSE(view.stage->shows("200"));
    view.stage->type("bread");
    CHECK(view.shows("bread"));
    CHECK_FALSE(view.stage->shows("120"));
    view.stage->press(keys::kPageUp, keys::kShift);
    CHECK_FALSE(view.stage->shows("bread"));
    view.stage->press(keys::kEnd, keys::kShift);
    CHECK(view.stage->shows("bread"));
}

TEST_CASE("new rows do not move what somebody reads further up") {
    Shown view("seq 1 200; while [ ! -e go ]; do sleep 0.02; done; seq 201 400; echo end" + kStays);
    NEEDS_A_SCREEN(view);
    REQUIRE(view.says("200"));
    for (int i = 0; i < 20; ++i) CHECK(view.stage->wheel(200, 200, 1));
    REQUIRE(view.stage->shows("120"));
    const float place = view.stage->place_of("120").y;
    const int before = view.changes;
    std::ofstream(view.home.shop() + "/go") << "now";
    REQUIRE(view.soon([&] { return view.changes > before; }));
    view.soon([&] { return view.pane->session->seconds() > 0 && view.changes > before + 1; });
    CHECK(view.stage->place_of("120").y == place);
}

TEST_CASE("in a program that fills the screen the wheel presses the arrows") {
    Shown view("printf '\\033[?1049h'; cat -v");
    NEEDS_A_SCREEN(view);
    REQUIRE(view.soon([&] { return terminal::Session::Turn(*view.pane->session)->full_screen(); }));
    CHECK(view.stage->wheel(200, 200, 1));
    CHECK(view.shows("^[[A^[[A^[[A"));
}

TEST_CASE("Ctrl and a click open the file, at its line") {
    Shown view("echo 'File \"bread.py\", line 7'; echo bread.py:12:3; echo gone.py:4" + kStays);
    NEEDS_A_SCREEN(view);
    std::ofstream(view.home.shop() + "/bread.py") << "bread";
    REQUIRE(view.says("gone.py:4"));
    view.click(2, 3);
    CHECK(view.opened.empty());
    view.stage->hold_keys(keys::kCtrl);
    view.click(2, 3);
    CHECK(view.soon([&] { return !view.opened.empty(); }));
    view.click(1, 8);
    CHECK(view.soon([&] { return view.opened.size() == 2; }));
    view.click(3, 3); // there is no such file
    platform::settle();
    view.stage->draw();
    REQUIRE(view.opened.size() == 2);
    const std::string path = view.home.shop() + "/bread.py";
    CHECK(view.opened[0] == std::tuple(path, 12, 3));
    CHECK(view.opened[1] == std::tuple(path, 7, 0));
    CHECK_FALSE(view.pane->link.works());

    view.stage->hover(view.x(3), view.y(2));
    CHECK(view.soon([&] { return view.pane->link.works(); }));
    view.stage->hold_keys(0);
    CHECK(view.soon([&] { return !view.pane->link.works(); }));
}

TEST_CASE("the letter under a full caret is drawn by the caret alone") {
    Shown view("printf 'bread\\r\\033[2 q'" + kStays); // on the b
    NEEDS_A_SCREEN(view);
    const auto has_line = [&](const std::string& words) { return ("\n" + view.stage->words() + "\n").find("\n" + words + "\n") != std::string::npos; };
    CHECK(view.soon([&] { return has_line("read") && has_line("b"); }));
}

TEST_CASE("the program learns the size of the panel and of the letters") {
    Shown view("trap 'stty size' WINCH; stty size" + kStays);
    NEEDS_A_SCREEN(view);
    const auto told = [&] {
        const terminal::Size size = view.pane->size_that_fits();
        return std::to_string(size.rows) + " " + std::to_string(size.columns);
    };
    const std::string first = told();
    CHECK(view.shows(first));
    view.stage->resize(700, 400);
    const std::string smaller = told();
    CHECK(smaller != first);
    CHECK(view.shows(smaller));
    view.font_size = 20;
    view.stage->draw();
    CHECK(told() != smaller);
    CHECK(view.shows(told()));
}

TEST_CASE("nothing is drawn while nothing happens") {
    Shown view("echo ready; sleep 100");
    NEEDS_A_SCREEN(view);
    REQUIRE(view.says("ready"));
    view.stage->wait(2);
    platform::settle();
    view.stage->draw();
    const int changes = view.changes;
    ::usleep(300000);
    platform::run_window_tasks();
    CHECK(view.changes == changes);
}
