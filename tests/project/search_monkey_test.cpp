// A monkey in the search of all files: random words, switches and replacing,
// while files change. Whenever the search rests, it must say what a slow and
// simple search says, and what it replaced must be what it promised.
#include "keys/keys.hpp"
#include "project/contents.hpp"
#include "project/only_in.hpp"
#include "project/search_desk.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace guoi;
namespace fs = std::filesystem;
using Desk = test::SearchDesk;
using Texts = std::map<std::string, std::string>; // by the path from the project

namespace {

class Monkey {
public:
    Monkey(unsigned seed, Desk& desk) : m_random(seed), m_desk(desk) {
        for (int i = 0; i < 12; ++i) disk();
    }

    // Once the index is there. The view was told first.
    void listen() {
        m_desk.index->also_tell([heard = m_heard, marker = m_desk.bakery.full(kMarker)](const std::vector<std::string>& paths) {
            if (std::ranges::find(paths, marker) != paths.end()) *heard = true;
        });
    }

    // Does one thing and says which.
    std::string act() {
        static constexpr std::array<std::pair<std::string_view, void (Monkey::*)()>, 22> kThings = {{
            {"ask", &Monkey::ask}, {"ask", &Monkey::ask}, {"ask", &Monkey::ask}, {"ask", &Monkey::ask},
            {"switch", &Monkey::turn}, {"switch", &Monkey::turn}, {"only in", &Monkey::filter}, {"only in", &Monkey::filter},
            {"replace field", &Monkey::open_or_close}, {"replace one", &Monkey::replace_one}, {"replace one", &Monkey::replace_one}, {"replace all", &Monkey::replace_all},
            {"look", &Monkey::look_around}, {"look", &Monkey::look_around}, {"look", &Monkey::look_around}, {"look", &Monkey::look_around},
            {"disk", &Monkey::disk}, {"disk", &Monkey::disk}, {"disk", &Monkey::disk},
            {"editor", &Monkey::type_in_editor}, {"editor", &Monkey::type_in_editor}, {"take back", &Monkey::take_back},
        }};
        const auto& [name, thing] = one_of(kThings);
        m_said = name;
        (this->*thing)();
        m_desk.stage->draw();
        return m_said;
    }

    // Waits until the search rests. Says what is wrong then; empty when nothing is.
    std::string trouble() {
        m_desk.stage->wait(0.5f);
        const std::string wanted = expected();
        const bool right = test::soon([&] {
            m_desk.stage->draw_when_asked();
            return m_desk.stage->shows(wanted) || (wanted == "Nothing found" && m_desk.stage->shows("Nothing left to replace"));
        });
        return !m_trouble.empty() ? m_trouble : right ? "" : "it should say \"" + wanted + "\", but says:\n" + m_desk.stage->words();
    }

private:
    static constexpr const char* kMarker = "heard"; // a file without a word in it

    int number(int from, int to) { return std::uniform_int_distribution<int>(from, to)(m_random); }
    template <class List>
    typename List::const_reference one_of(const List& list) { return list[static_cast<std::size_t>(number(0, static_cast<int>(list.size()) - 1))]; }
    void say(const std::string& more) { m_said += ' ' + more; }

    // ── The slow and simple search ──────────────────────────────────────────

    // Asked of the file, because the rules are typed in and saved like any other text.
    [[nodiscard]] bool hides_logs() const {
        return ('\n' + project::read_contents(m_desk.bakery.full(".gitignore")).text).find("\n*.log\n") != std::string::npos;
    }
    [[nodiscard]] Texts texts() const {
        Texts out;
        const bool without_logs = hides_logs();
        for (const auto& entry : fs::recursive_directory_iterator(m_desk.bakery.path)) {
            const std::string path = m_desk.short_path(entry.path().string());
            if (!entry.is_regular_file() || path == kMarker || (without_logs && path.ends_with(".log"))) continue;
            const auto open = m_desk.open_files.find(entry.path().string());
            const auto contents = project::read_contents(entry.path().string());
            if (open != m_desk.open_files.end() && open->second.unsaved) out[path] = open->second.text.str();
            else if (contents.kind == project::Contents::Kind::text) out[path] = contents.text;
        }
        return out;
    }
    // The text with one match replaced, or all of them; how many there are.
    std::size_t replaced(const std::string& path, std::string& text, int only = -1) const {
        if (!project::OnlyIn(m_only_in, m_desk.bakery.path.string()).takes(path)) return 0;
        text::Matcher matcher(m_wanted);
        std::size_t count = 0, from = 0;
        std::string out;
        (void)matcher.each(text, [&](const text::Match& match) {
            const bool now = only < 0 || static_cast<int>(count) == only;
            ++count;
            if (!now) return true;
            out += text.substr(from, match.start - from) + (m_wanted.pattern ? text::fill_in(m_replacement, match.groups) : m_replacement);
            from = match.end;
            return true;
        });
        text = out + text.substr(from);
        return count;
    }
    [[nodiscard]] std::string expected() const {
        if (m_wanted.words.empty()) return "Results appear as you type";
        if (const std::string wrong = text::Matcher(m_wanted).trouble(); !wrong.empty()) return wrong;
        std::size_t hits = 0, files = 0;
        for (auto [path, text] : texts()) {
            const std::size_t here = replaced(path, text);
            hits += here;
            files += here > 0 ? 1 : 0;
        }
        if (hits == 0) return "Nothing found";
        return std::to_string(hits) + (hits == 1 ? " match in " : " matches in ") + std::to_string(files) + (files == 1 ? " file" : " files");
    }

    // ── A person ────────────────────────────────────────────────────────────

    void in_the_field() {
        m_desk.search->start("");
        m_desk.stage->draw();
    }
    void fill(const std::string& words) {
        m_desk.stage->press('A', keys::kCtrl);
        m_desk.stage->press(keys::kBackspace);
        m_desk.stage->type(words);
    }
    void ask() {
        static const std::vector<std::string> kWords = {"price", "PRICE", "e", "total", "x", "\u00e9", "nothing here", "pri.e", "\\bprice\\b", "price|total", "(p)rice", "\\d+", "["};
        m_wanted.words = one_of(kWords);
        say(m_wanted.words);
        m_desk.search->start(m_wanted.words);
        if (number(0, 2) != 0) return;
        in_the_field(); // typed on while it searches
        m_wanted.words = one_of(kWords);
        say("then " + m_wanted.words);
        fill(m_wanted.words);
    }
    void turn() {
        static constexpr std::array<std::pair<int, bool text::SearchFor::*>, 3> kSwitches = {
            {{'C', &text::SearchFor::match_case}, {'W', &text::SearchFor::whole_word}, {'R', &text::SearchFor::pattern}}};
        const auto& [key, way] = one_of(kSwitches);
        say(std::string(1, static_cast<char>(key)));
        in_the_field();
        m_desk.stage->press(key, keys::kAlt);
        m_wanted.*way = !(m_wanted.*way);
    }
    // What stands in the field for the files.
    [[nodiscard]] std::string only_in_field() const { return m_only_in.empty() ? "Files, such as *.py or shop/" : m_only_in; }
    void filter() {
        const std::vector<std::string> filters = {"*.py", "shop/", "!web", "", "", ".ts", "nowhere", m_desk.bakery.full("shop")};
        if (!m_desk.stage->click(only_in_field())) return blame("the field for the files is gone");
        m_only_in = one_of(filters);
        say(m_only_in);
        fill(m_only_in);
    }
    // Afterwards it is open, and has the keyboard.
    void open_replacing() {
        if (!m_replaces) return open_or_close();
        open_or_close();
        open_or_close();
    }
    void open_or_close() {
        in_the_field();
        m_desk.stage->press('H', keys::kCtrl | keys::kShift);
        m_replaces = !m_replaces;
        if (!m_replaces) return;
        static const std::vector<std::string> kNew = {"Q", "", "QQ", "Q$1Q"};
        m_replacement = one_of(kNew);
        // It would be found again: a "1" is what this one looks for.
        if (m_wanted.words == "\\d+") m_replacement = "Q";
        say(m_replacement);
        fill(m_replacement);
    }
    // What another program wrote is heard of a moment later. A file that is replaced
    // in between is left alone, which is right, and would look like a mistake here.
    void hear_of_the_disk() {
        if (!std::exchange(m_disk_changed, false)) return;
        // There are no news of what was there when the folders were read.
        const auto all_read = std::make_shared<bool>(false);
        m_desk.index->when_complete([all_read] { *all_read = true; });
        if (!test::soon([&] { return m_desk.stage->draw_when_asked(), *all_read; })) return blame("the folders are never read");
        *m_heard = false;
        m_desk.bakery.write(kMarker, ""); // news come in the order of what happened
        if (!test::soon([&] { return m_desk.stage->draw_when_asked(), *m_heard; })) blame("nobody heard of the disk");
    }
    bool ready_to_replace() {
        hear_of_the_disk();
        open_replacing();
        const std::string wrong = trouble();
        if (!wrong.empty()) blame(wrong);
        return wrong.empty() && m_desk.stage->shows(" in ") && expected().find(" in ") != std::string::npos;
    }
    void replace_one() {
        if (!ready_to_replace()) return;
        const Texts before = texts();
        in_the_field();
        for (int i = number(1, 4); i > 0; --i) m_desk.stage->press(keys::kDown);
        m_desk.stage->press(keys::kEnter, keys::kCtrl);
        m_desk.stage->wait(0.5f);
        if (!m_desk.loses("Replacing") || !test::soon([&] { return m_desk.stage->draw(), texts() != before; })) return blame("nothing was replaced");
        int changed = 0;
        for (const auto& [path, text] : texts()) {
            if (text == before.at(path)) continue;
            ++changed;
            if (!is_replaced(path, before.at(path), text)) blame(path + " is not what was promised");
        }
        if (changed != 1) blame(std::to_string(changed) + " files changed instead of one");
    }
    // One match, or all of them when the row of the file was chosen.
    [[nodiscard]] bool is_replaced(const std::string& path, const std::string& before, const std::string& after) const {
        std::string all = before;
        const auto count = static_cast<int>(replaced(path, all));
        for (int i = 0; i < count; ++i) {
            std::string one = before;
            (void)replaced(path, one, i);
            if (one == after) return true;
        }
        return all == after;
    }
    void replace_all() {
        if (!ready_to_replace()) return;
        Texts wanted = texts();
        for (auto& [path, text] : wanted) (void)replaced(path, text);
        if (!m_desk.stage->click("Replace all") || !m_desk.stage->click("Replace")) return blame("no way to replace everything");
        if (!test::soon([&] { return m_desk.stage->draw(), texts() == wanted; })) blame("the files are not what was promised");
    }
    void look_around() {
        static constexpr std::array<int, 12> kKeys = {keys::kDown, keys::kDown, keys::kDown, keys::kUp, keys::kPageDown, keys::kPageUp, keys::kHome,
                                             keys::kEnd, keys::kLeft, keys::kRight, keys::kEnter, keys::kEscape};
        if (number(0, 1) == 0) in_the_field();
        for (int i = number(1, 6); i > 0; --i) {
            const int pressed = one_of(kKeys);
            // In a field it clears what is typed.
            const bool in_list = m_desk.stage->keyboard() == "search " + m_desk.bakery.path.string();
            if (pressed != keys::kEscape || in_list) m_desk.stage->press(pressed);
        }
        // Below the last field and the numbers, and left of the buttons that replace.
        const bamboo::Rect above = m_desk.stage->place_of(only_in_field());
        m_desk.stage->click(static_cast<float>(number(10, 240)), above.y + static_cast<float>(number(65, 330)));
    }

    // ── Other programs, and the editor ──────────────────────────────────────

    std::string some_text() {
        static constexpr std::array<std::string_view, 12> kLines = {
            "price = 3", "def total(basket):", "    return price * 1.2", "PRICE", "the price of the pricelist", "\u00e9t\u00e9 \u00c9T\u00c9", "", "", "e e e",
            "x", "\tprice\ttotal", "let price = basket.price; // price"};
        std::string out;
        const std::string end = number(0, 3) == 0 ? "\r\n" : "\n";
        for (int i = number(0, 12); i > 0; --i) out += std::string(one_of(kLines)) + end;
        if (number(0, 3) == 0) out += "price";
        return out;
    }
    void disk() {
        static constexpr std::array<std::string_view, 9> kFiles = {"readme.md", "main.py", "shop/orders.py", "shop/prices.py", "shop/api/client.ts",
                                                                   "web/cart.ts", "web/notes.log", "build.log", "web/price.css"};
        const std::string name(one_of(kFiles));
        const std::string path = m_desk.bakery.full(name);
        const auto open = m_desk.open_files.find(path);
        say(name);
        m_disk_changed = true;
        switch (number(0, 7)) {
        case 0: m_desk.open_files.erase(path); fs::remove(path); return say("deleted");
        case 1: m_desk.bakery.write(".gitignore", hides_logs() ? "" : "*.log\n"); return say("rules");
        case 2: m_desk.open_files.erase(path); m_desk.bakery.write(name, std::string("price\0price", 11)); return say("no text");
        default: break;
        }
        m_desk.bakery.write(name, some_text());
        // The window reads an open file again, unless somebody typed in it.
        if (open != m_desk.open_files.end() && !open->second.unsaved) open->second.text = text::Text(project::read_contents(path).text);
    }
    void type_in_editor() {
        const Texts all = texts();
        if (all.empty()) return;
        const auto file = std::next(all.begin(), number(0, static_cast<int>(all.size()) - 1));
        const std::string path = m_desk.bakery.full(file->first);
        say(file->first);
        const int what = number(0, 3);
        if (what == 0) return m_desk.type_in(file->first, some_text() + file->second), say("typed");
        if (what == 1) return m_desk.type_in(file->first, "price\n" + file->second), say("one more");
        // Opened, or saved.
        Desk::Open& open = m_desk.open_files[path];
        if (open.unsaved) m_desk.bakery.write(file->first, file->second), m_disk_changed = true;
        open = {text::Text(project::read_contents(path).text), false, open.before};
    }
    void take_back() {
        if (m_desk.open_files.empty()) return;
        const std::string path = m_desk.short_path(std::next(m_desk.open_files.begin(), number(0, static_cast<int>(m_desk.open_files.size()) - 1))->first);
        say(path);
        m_desk.take_back(path);
    }

    void blame(const std::string& words) {
        if (m_trouble.empty()) m_trouble = words;
    }

    std::mt19937 m_random;
    Desk& m_desk;
    text::SearchFor m_wanted;
    std::string m_only_in;
    std::string m_replacement;
    bool m_replaces = false;
    bool m_disk_changed = false;
    std::shared_ptr<bool> m_heard = std::make_shared<bool>(false);
    std::string m_trouble;
    std::string m_said;
};

void play(unsigned seed, int steps) {
    Desk desk;
    Monkey monkey(seed, desk);
    desk.open();
    if (!desk.stage->works()) return;
    monkey.listen();
    std::string story;
    for (int step = 0; step < steps; ++step) {
        story += ", " + monkey.act();
        if (story.size() > 900) story.erase(0, story.size() - 900);
        if (step % 4 != 3) continue;
        const std::string wrong = monkey.trouble();
        INFO("seed ", seed, ", step ", step, ": ...", story);
        REQUIRE_MESSAGE(wrong.empty(), wrong);
    }
}

} // namespace

TEST_CASE("whatever is asked and replaced, the search says what is in the files") {
    for (unsigned seed = 1; seed <= 3; ++seed) play(seed, 60);
}

// guoi_project_tests --no-skip -tc="monkeys in the search*" ; MONKEYS=1000 starts at that seed.
TEST_CASE("monkeys in the search" * doctest::skip()) {
    const char* const first = std::getenv("MONKEYS");
    const unsigned from = first ? static_cast<unsigned>(std::atoi(first)) : 100;
    for (unsigned seed = from; seed < from + 20; ++seed) play(seed, 200);
}
