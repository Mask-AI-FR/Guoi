// A monkey at the keyboard: random keys, clicks, commands and changes from
// outside. The seed makes every run the same. It finds what nobody thought of.
#include "editor/hands.hpp"
#include "editor/screen.hpp"
#include "platform/tasks.hpp"
#include "text/encoding.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

using guoi::editor::Cursor;
using guoi::test::Hands;
using guoi::text::Change;
using guoi::text::Position;
using guoi::text::Range;
using guoi::text::Text;
namespace keys = guoi::keys;

std::string start_text() {
    std::string out = "import os\nfrom shop import (\n    one,\n    two,\n)\n\n@dataclass\nclass Item:\n"
                      "    name: str = 'é漢字👩‍👩‍👧 café'\n\tprice: int  # a tab\n\n"
                      "    def cost(self, a=(1, [2, {3: \"x\"}])):\n        \"\"\"Several\n        lines\"\"\"\n"
                      "        return self.price * self.quantity\n\n\ndef long_line():\n    return \"";
    for (int i = 0; i < 60; ++i) out += "word " + std::to_string(i) + ' ';
    return out + "\"\n\n    \n\t\t\ndef last(): pass";
}

// Follows the text the way a language server does: it hears only what changed.
class Follower {
public:
    explicit Follower(const Text& text) : m_known(text.str()) {}

    void hear(const Text& now, const std::vector<Change>& changes) {
        const Text before(m_known);
        for (const Change& change : changes) {
            if (change.at + change.removed > m_known.size()) return blame("a change outside the text");
            m_known.replace(change.at, change.removed, change.added, '\0');
        }
        const std::string text = now.str();
        const bool same = text.size() == m_known.size() && std::equal(text.begin(), text.end(), m_known.begin(), [](char is, char known) { return known == '\0' || is == known; });
        if (!same) blame("what changed is more than what was said");
        if (changes.size() == 1) look_at_places(before, now, changes.front());
        m_known = text;
    }
    [[nodiscard]] const std::string& trouble() const { return m_trouble; }
    [[nodiscard]] const std::string& known() const { return m_known; }

private:
    void look_at_places(const Text& before, const Text& now, const Change& change) {
        const bool right = change.start == before.position(change.at) && change.old_end == before.position(change.at + change.removed) &&
                           change.new_end == now.position(change.at + change.added);
        if (!right) blame("line and column of a change are wrong");
    }
    void blame(std::string words) {
        if (m_trouble.empty()) m_trouble = std::move(words);
    }

    std::string m_known;
    std::string m_trouble;
};

// A byte that is not the first one of its letter.
bool goes_on(char byte) { return (static_cast<unsigned char>(byte) & 0xC0) == 0x80; }

// Whoever types looks at the caret. While it is well inside the window, neither
// a letter nor a step along the line is a reason to move the text.
class Eyes {
public:
    Eyes(Hands& hands, const guoi::editor::Options& options)
        : m_hands(hands), m_sizes(guoi::editor::sizes_for(options.font_size, hands.document.text().line_count())), m_before(look(options)) {}

    // Empty when the text stayed where it was.
    [[nodiscard]] std::string trouble() {
        if (!m_before || m_hands.view.caret().line != m_before->place.line) return "";
        const std::optional<int> before = cells(m_before->text, m_before->place);
        const std::optional<int> after = cells(m_hands.document.text(), m_hands.view.caret());
        const std::optional<bamboo::Rect> now = m_hands.caret_box();
        if (now && std::abs(now->y - m_before->box.y) > 0.5f) return "the text jumped up or down";
        if (!before || !after) return "";
        const float x = m_before->box.x + static_cast<float>(*after - *before) * m_sizes.cell;
        if (x < m_sizes.text + 4 * m_sizes.cell || x > m_hands.area().w - 6 * m_sizes.cell) return "";
        if (!now) return "the caret went out of sight";
        return std::abs(now->x - x) > 1.5f ? "the text jumped sideways, the caret is at " + std::to_string(now->x) + " instead of " + std::to_string(x) : "";
    }

private:
    struct Seen {
        Text text;
        Position place;
        bamboo::Rect box;
    };
    [[nodiscard]] std::optional<Seen> look(const guoi::editor::Options& options) {
        const std::vector<Cursor>& cursors = m_hands.document.cursors();
        const std::optional<bamboo::Rect> box = m_hands.caret_box();
        if (options.wrap || cursors.size() != 1 || !cursors.front().empty() || !box) return std::nullopt;
        if (box->y < 2 * m_sizes.row || box->y > m_hands.area().h - 3 * m_sizes.row) return std::nullopt;
        return Seen{m_hands.document.text(), m_hands.view.caret(), *box};
    }
    // Only where a letter is a cell. The one behind the caret counts too: it may
    // be a sign that joins the letter before it.
    [[nodiscard]] static std::optional<int> cells(const Text& text, Position place) {
        const std::string line = text.line(place.line).substr(0, static_cast<std::size_t>(place.column) + 1);
        const bool plain = std::all_of(line.begin(), line.end(), [](char letter) { return letter >= ' ' && letter <= '~'; });
        return plain ? std::optional(place.column) : std::nullopt;
    }

    Hands& m_hands;
    guoi::editor::Sizes m_sizes;
    std::optional<Seen> m_before;
};

class Monkey {
public:
    Monkey(unsigned seed, Hands& hands) : m_random(seed), m_hands(hands) {}

    // Empty when the text never jumped under somebody's eyes.
    [[nodiscard]] const std::string& jumped() const { return m_jumped; }

    // Does one thing and says which.
    std::string act() {
        static constexpr std::array<std::pair<std::string_view, void (Monkey::*)()>, 26> kThings = {{
            {"type", &Monkey::type}, {"type", &Monkey::type}, {"type", &Monkey::type}, {"type", &Monkey::type},
            {"key", &Monkey::key}, {"key", &Monkey::key}, {"key", &Monkey::key}, {"key", &Monkey::key}, {"key", &Monkey::key},
            {"command", &Monkey::command}, {"command", &Monkey::command}, {"command", &Monkey::command}, {"command", &Monkey::command},
            {"click", &Monkey::click}, {"click", &Monkey::click}, {"drag", &Monkey::drag}, {"margin", &Monkey::margin},
            {"scroll", &Monkey::scroll}, {"options", &Monkey::options}, {"edits from outside", &Monkey::outside},
            {"another text on disk", &Monkey::disk}, {"snippet", &Monkey::snippet}, {"pointer", &Monkey::pointer}, {"card and marks", &Monkey::extras},
            {"another size", &Monkey::resize}, {"told by others", &Monkey::told},
        }};
        const auto& [name, thing] = kThings[static_cast<std::size_t>(number(0, static_cast<int>(kThings.size()) - 1))];
        m_said = name;
        (this->*thing)();
        if (number(0, 15) == 0) {
            guoi::platform::settle(); // new colours, folds and places found
            m_hands.build();
        }
        return m_said;
    }

private:
    int number(int from, int to) { return std::uniform_int_distribution<int>(from, to)(m_random); }
    template <class List>
    auto one_of(const List& list) { return list[static_cast<std::size_t>(number(0, static_cast<int>(std::size(list)) - 1))]; }
    Hands::At at() { return {number(-2, 36), number(-3, 170)}; }
    int mods() {
        static constexpr std::array kMods = {0, 0, 0, 0, keys::kShift, keys::kShift, keys::kCtrl, keys::kCtrl | keys::kShift, keys::kAlt};
        return one_of(kMods);
    }
    // Any line and column, or one in the middle of a letter of several bytes.
    Position place() {
        const Text& text = m_hands.document.text();
        if (number(0, 1) == 0) return {number(-1, text.line_count() + 2), number(-1, 40)};
        const std::string bytes = text.str();
        const auto from = bytes.begin() + number(0, static_cast<int>(bytes.size()));
        const auto inside = static_cast<std::size_t>(std::find_if(from, bytes.end(), goes_on) - bytes.begin());
        const int line = text.line_at(inside);
        return {line, static_cast<int>(inside - text.line_start(line))};
    }
    Range range() {
        const Position start = place();
        return {start, number(0, 2) == 0 ? place() : Position{start.line, start.column + number(0, 6)}};
    }

    void type() {
        static constexpr std::array<std::string_view, 30> kSigns = {"a", "b", "c", " ", " ", "_", "(", ")", "[", "]", "{", "}", "\"", "'", "`", ":", ",", "é",
                                                                    "漢", "e\u0301", "👩‍👩‍👧", "#", "<", ">", "/", "*", "-", "1", "return", "\t"};
        const std::string_view sign = one_of(kSigns);
        m_said += ' ' + std::string(sign);
        Eyes eyes(m_hands, m_options);
        m_hands.type(sign);
        m_jumped = eyes.trouble();
    }
    void key() {
        static constexpr std::array kKeys = {keys::kLeft, keys::kRight, keys::kUp, keys::kDown, keys::kHome, keys::kEnd, keys::kPageUp, keys::kPageDown,
                                             keys::kBackspace, keys::kBackspace, keys::kDelete, keys::kEnter, keys::kEnter, keys::kTab, keys::kEscape};
        const int key = one_of(kKeys);
        const int held = mods();
        m_said += ' ' + std::to_string(key) + '+' + std::to_string(held);
        Eyes eyes(m_hands, m_options);
        m_hands.press(key, held);
        // These scroll on purpose. Escape closes the find bar, and with it goes the
        // room above the first line.
        const bool scrolls = (held & keys::kCtrl) != 0 || key == keys::kPageUp || key == keys::kPageDown || key == keys::kEscape;
        if (!scrolls) m_jumped = eyes.trouble();
    }
    void command() {
        const std::vector<keys::Command> all = m_hands.view.commands();
        const keys::Command& one = all[static_cast<std::size_t>(number(0, static_cast<int>(all.size()) - 1))];
        m_said += ' ' + one.id;
        one.run();
        m_hands.build();
    }
    void click() { m_hands.click(at(), mods(), number(1, 3)); }
    void drag() {
        m_hands.hold(at(), mods());
        for (int i = number(1, 3); i > 0; --i) m_hands.drag(at());
        m_hands.wait(); // held outside, the text goes on
        m_hands.let_go();
    }
    void margin() { m_hands.click_pixel(static_cast<float>(number(-3, 58)), static_cast<float>(number(-20, 820)), mods()); }
    void scroll() {
        if (m_hands.wheel(static_cast<float>(number(-3, 3)), static_cast<float>(number(-3, 3)), mods())) return;
        m_hands.scroll_to(static_cast<float>(number(0, 900)));
    }
    void told() { // what the window and smart help do with a view
        switch (number(0, 3)) {
        case 0: m_hands.view.insert(number(0, 1) == 0 ? "two\nlines" : "word"); break;
        case 1: m_hands.view.select(range()); break;
        case 2: m_hands.view.scroll_to_line(number(-2, 60)); break;
        default: m_hands.view.focus();
        }
        m_hands.build();
    }
    void options() {
        m_options.wrap = number(0, 1) == 1;
        m_options.tab_size = number(1, 8);
        m_options.tabs = number(0, 3) == 0;
        m_options.close_brackets = number(0, 3) != 0;
        m_options.font_size = static_cast<float>(number(8, 24));
        m_hands.view.set_options(m_options);
        m_hands.build();
    }
    void resize() { m_hands.resize(static_cast<float>(number(0, 900)), static_cast<float>(number(0, 800))); }
    void outside() {
        // A server may answer about a text that is gone: any place can come.
        std::vector<std::pair<Range, std::string>> edits;
        for (int i = number(1, 3); i > 0; --i) edits.emplace_back(range(), number(0, 1) == 0 ? "" : "new\n  words");
        m_hands.view.apply(edits);
        m_hands.build();
    }
    void disk() {
        std::string text = m_hands.text();
        const auto from = static_cast<std::size_t>(number(0, static_cast<int>(text.size())));
        // Only whole letters come from a file.
        const std::size_t start = m_hands.document.text().offset({m_hands.document.text().position(from).line, 0});
        text.insert(start, number(0, 1) == 0 ? "# written by another program\n" : "é");
        m_hands.document.replace_all(Text(text));
        m_hands.build();
    }
    void snippet() {
        static constexpr std::array<std::string_view, 4> kSnippets = {"for ${1:name} in ${2:list}:\n\tprint($1)\n$0", "$1$1($2)", "done", "${1:a}\n${1}\n\\$"};
        const Position caret = m_hands.view.caret();
        const Range replaced = number(0, 3) == 0 ? range() : Range{{caret.line, std::max(caret.column - number(0, 3), 0)}, caret};
        std::vector<std::pair<Range, std::string>> also;
        if (number(0, 1) == 0) also.emplace_back(Range{}, "import more\n");
        m_hands.view.insert_snippet(replaced, one_of(kSnippets), also);
        m_hands.build();
    }
    void pointer() {
        m_hands.rest(at());
        if (number(0, 1) == 0) m_hands.wait();
        if (number(0, 1) == 0) m_hands.leave_code();
        if (number(0, 1) == 0) m_hands.right_click(at());
        m_hands.wait();
    }
    void extras() {
        using guoi::editor::Mark;
        m_hands.view.set_marks({{range(), Mark::Level::error, "wrong", "", ""}, {range(), Mark::Level::hint, "advice", "", ""}});
        const std::string card = number(0, 1) == 0 ? "list" : "help";
        const auto height = static_cast<float>(number(20, 300));
        if (number(0, 2) == 0) m_hands.view.hide_card(card);
        else m_hands.view.show_card(card, {place(), number(0, 1) == 0, 200, height, [card](bamboo::Ui&) { return bamboo::div().key(card); }});
        if (number(0, 1) == 0) m_hands.document.mark_saved();
        m_hands.build();
    }

    std::mt19937 m_random;
    Hands& m_hands;
    guoi::editor::Options m_options;
    std::string m_said;
    std::string m_jumped;
};

// Empty when the text is whole, and every cursor is in it, between two letters
// and in order.
std::string trouble_with(const guoi::editor::Document& document) {
    const std::string text = document.text().str();
    const auto between = [&](std::size_t at) { return at == text.size() || !goes_on(text[at]); };
    std::size_t before = 0;
    if (!guoi::text::valid_utf8(text)) return "a letter was cut in two";
    if (document.cursors().empty()) return "no cursor";
    for (const Cursor& cursor : document.cursors()) {
        if (cursor.to() > text.size()) return "a cursor outside the text";
        if (!between(cursor.anchor) || !between(cursor.head)) return "a cursor inside a letter";
        if (cursor.from() < before) return "cursors that are not in order";
        before = cursor.to();
    }
    return "";
}

// Empty when both cards can be read.
std::string trouble_with_cards(const Hands& hands) {
    const auto list = hands.card_with("list");
    const auto help = hands.card_with("help");
    if (!list || !help) return "";
    const float across = std::max(list->x - help->x - help->w, help->x - list->x - list->w);
    const float down = std::max(list->y - help->y - help->h, help->y - list->y - list->h);
    return std::max(across, down) > 2 ? "" : "cards that touch each other";
}

void play(unsigned seed, int steps) {
    static constexpr std::array<std::string_view, 5> kFiles = {"shop.py", "shop.cpp", "shop.html", "shop.json", "shop.txt"};
    const Text start(start_text());
    Hands hands(start, guoi::syntax::language_for(std::string(kFiles[seed % kFiles.size()])), {});
    Follower follower(start);
    hands.document.listen([&](const Text& now, const auto& changes) { follower.hear(now, changes); });
    Monkey monkey(seed, hands);
    std::string story;
    const auto trouble = [&] {
        const std::string heard = follower.known() == hands.text() ? "" : "a change nobody heard of";
        const std::string seen = hands.changed_silently() ? "another picture, and nobody asked for a new drawing" : "";
        return follower.trouble() + trouble_with(hands.document) + trouble_with_cards(hands) + heard + seen + monkey.jumped();
    };
    for (int step = 0; step < steps; ++step) {
        const std::string did = monkey.act();
        story = (story + ", " + did).substr(story.size() > 300 ? story.size() - 300 : 0);
        const std::string wrong = trouble();
        INFO("seed ", seed, ", step ", step, ": ...", story);
        REQUIRE_MESSAGE(wrong.empty(), wrong);
    }
    INFO("seed ", seed, ", everything undone and done again");
    while (hands.document.redo()) {} // the last thing it did may have been an undo
    const std::string end = hands.text();
    while (hands.document.undo()) REQUIRE_MESSAGE(trouble().empty(), trouble());
    hands.build();
    CHECK(hands.text() == start.str());
    while (hands.document.redo()) REQUIRE_MESSAGE(trouble().empty(), trouble());
    hands.build();
    CHECK(hands.text() == end);
}

} // namespace

TEST_CASE("whatever keys are pressed, no letter is lost and undo brings everything back") {
    for (unsigned seed = 1; seed <= 5; ++seed) play(seed, 500);
}

// guoi_editor_tests -tc="*monkeys*" --no-skip ; MONKEYS=1000 starts at that seed.
TEST_CASE("a crowd of monkeys" * doctest::skip()) {
    const char* const first = std::getenv("MONKEYS");
    const unsigned from = first ? static_cast<unsigned>(std::atoi(first)) : 100;
    for (unsigned seed = from; seed < from + 60; ++seed) play(seed, 1500);
}
