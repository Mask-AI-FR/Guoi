// A monkey in the tree of files: random clicks, keys, names and dragging, while
// other programs change the disk. It finds what nobody thought of. Whatever it
// does, no text is lost or doubled: each one is in the project or in the trash.
#include "keys/keys.hpp"
#include "project/files_desk.hpp"

#include <doctest/doctest.h>

#include <fcntl.h>
#include <stdio.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace guoi;
namespace fs = std::filesystem;
using Desk = test::FilesDesk;

namespace {

// "Show in the file manager" must not open one on the screen of the person who
// runs the tests, so no program is found meanwhile.
struct NoPrograms {
    std::string path = std::getenv("PATH") ? std::getenv("PATH") : "";
    NoPrograms() { ::setenv("PATH", "/nowhere", 1); }
    ~NoPrograms() { ::setenv("PATH", path.c_str(), 1); }
    NoPrograms(const NoPrograms&) = delete;
    NoPrograms& operator=(const NoPrograms&) = delete;
};

class Monkey {
public:
    Monkey(unsigned seed, Desk& desk) : m_random(seed), m_desk(desk) {
        for (const char* name : {"readme.md", "shop/orders.py", "shop/prices.py", "shop/api/client.ts", "web/cart.js", "web/cart.css", "web/build/cart.js",
                                 "notes/\u00e9t\u00e9.txt", "notes/list.txt", "main.py"}) {
            make(m_desk.bakery.path / name);
        }
    }

    // Does one thing and says which.
    std::string act() {
        static constexpr std::array<std::pair<std::string_view, void (Monkey::*)()>, 26> kThings = {{
            {"click", &Monkey::click}, {"click", &Monkey::click}, {"click", &Monkey::click}, {"click", &Monkey::click},
            {"key", &Monkey::key}, {"key", &Monkey::key}, {"key", &Monkey::key}, {"key", &Monkey::key}, {"key", &Monkey::key},
            {"type", &Monkey::type}, {"type", &Monkey::type}, {"type", &Monkey::type},
            {"menu", &Monkey::menu}, {"menu", &Monkey::menu}, {"answer", &Monkey::answer}, {"answer", &Monkey::answer},
            {"drag", &Monkey::drag}, {"drag", &Monkey::drag}, {"drag", &Monkey::drag},
            {"wait", &Monkey::wait}, {"wait", &Monkey::wait}, {"wait", &Monkey::wait},
            {"window", &Monkey::window}, {"disk", &Monkey::disk}, {"disk", &Monkey::disk}, {"disk", &Monkey::disk},
        }};
        const auto& [name, thing] = one_of(kThings);
        m_said = name;
        (this->*thing)();
        m_desk.stage->draw();
        return m_said;
    }

    // What is wrong on the disk; empty when nothing is.
    std::string trouble() const {
        platform::settle();
        std::map<std::string, int> found;
        for (const auto& entry : fs::recursive_directory_iterator(m_desk.bakery.outside)) {
            if (!entry.is_regular_file() || entry.is_symlink()) continue;
            if (const auto text = platform::read_file(entry.path()); text && text->starts_with("text ")) ++found[*text];
        }
        for (const std::string& text : m_texts) {
            if (found[text] != 1) return "\"" + text + "\" is there " + std::to_string(found[text]) + " times";
        }
        const bool escaped = fs::exists(m_desk.bakery.outside / "out.txt") || fs::exists(m_desk.bakery.outside / "y") || fs::exists("/abs");
        return escaped ? "a file was made outside the project" : "";
    }

    // True when the tree says the same as the disk.
    bool tree_is_right() const {
        std::vector<std::string> there, shown;
        for (const auto& entry : fs::directory_iterator(m_desk.bakery.path)) there.push_back(entry.path().filename().string());
        std::erase(there, ".git");
        for (const project::Entry& entry : m_desk.index->folder(m_desk.bakery.path.string())) shown.push_back(entry.name);
        std::ranges::sort(there);
        std::ranges::sort(shown);
        return there == shown;
    }

private:
    int number(int from, int to) { return std::uniform_int_distribution<int>(from, to)(m_random); }
    template <class List>
    typename List::const_reference one_of(const List& list) { return list[static_cast<std::size_t>(number(0, static_cast<int>(list.size()) - 1))]; }
    float across() { return static_cast<float>(number(0, 330)); }
    float down() { return static_cast<float>(number(0, number(0, 2) == 0 ? 500 : 250)); }

    void say(const std::string& more) { m_said += ' ' + more; }

    // ── A person ────────────────────────────────────────────────────────────

    void click() {
        const float x = across(), y = down();
        say(std::to_string(static_cast<int>(x)) + "," + std::to_string(static_cast<int>(y)));
        m_desk.stage->click(x, y);
    }
    void key() {
        static constexpr std::array<int, 17> kKeys = {keys::kLeft, keys::kRight, keys::kRight, keys::kUp, keys::kDown, keys::kDown, keys::kHome, keys::kEnd, keys::kPageUp,
                                             keys::kPageDown, keys::kEnter, keys::kEnter, keys::kDelete, keys::kEscape, keys::kTab, keys::kF1 + 1, keys::kF1 + 1};
        static constexpr std::array<int, 8> kMods = {0, 0, 0, 0, 0, 0, keys::kShift, keys::kCtrl};
        const int pressed = one_of(kKeys), held = one_of(kMods);
        say(std::to_string(pressed) + "+" + std::to_string(held));
        m_desk.stage->press(pressed, held);
    }
    void type() {
        static const std::vector<std::string> kWords = {"new.txt", "main.py", "a/b/c.txt", "docs/", "..", "../out.txt", "/abs", " ", "\u00e9t\u00e9", "o", "sh", ".hidden",
                                                        "x/../../y", "list.txt", std::string(300, 'n'), "two words.md", "a\\b", "shop"};
        const std::string& words = one_of(kWords);
        say(words.substr(0, 20));
        m_desk.stage->type(words);
        if (number(0, 1) == 0) m_desk.stage->press(keys::kEnter);
    }
    void menu() {
        static constexpr std::array<std::string_view, 7> kEntries = {"New file", "New folder", "Rename", "Copy path", "Open a terminal here", "Show in the file manager",
                                                                     "Move to the trash"};
        m_desk.stage->right_click(across(), down());
        const std::string_view entry = one_of(kEntries);
        if (number(0, 3) != 0 && m_desk.stage->click(entry)) say(std::string(entry));
    }
    void answer() {
        static constexpr std::array<std::string_view, 4> kAnswers = {"Move to the trash", "Move to the trash", "Cancel", "Move back"};
        const std::string_view words = one_of(kAnswers);
        if (m_desk.stage->click(words)) say(std::string(words));
    }
    void drag() {
        const fs::path from = any(true);
        if (!m_desk.stage->pick_up(from.filename().string())) return;
        say(from.filename().string());
        for (int i = number(1, 4); i > 0; --i) {
            m_desk.stage->carry_to(across(), down());
            m_desk.stage->wait(static_cast<float>(number(0, 9)) / 10);
        }
        if (number(0, 4) == 0) m_desk.stage->press(keys::kEscape);
        m_desk.stage->let_go();
    }
    void wait() {
        m_desk.stage->wait(static_cast<float>(number(0, 20)) / 10);
        if (number(0, 1) == 0) platform::settle();
    }
    void window() {
        switch (number(0, 5)) {
        case 0: m_desk.files->new_file(); return say("new file");
        case 1: m_desk.files->new_folder(); return say("new folder");
        case 2: m_desk.files->focus(); return say("focus");
        case 3: m_desk.index->refresh(); return say("came back");
        default: m_desk.files->show(any(false).string()); return say("show");
        }
    }

    // ── Other programs ──────────────────────────────────────────────────────

    // Something in the project; the project itself when there is nothing.
    fs::path any(bool folders_too) {
        std::vector<fs::path> all;
        std::error_code error;
        for (auto at = fs::recursive_directory_iterator(m_desk.bakery.path, error); !error && at != fs::recursive_directory_iterator(); at.increment(error)) {
            if (folders_too || !at->is_directory(error)) all.push_back(at->path());
        }
        std::ranges::sort(all); // the disk gives them in any order
        return all.empty() ? m_desk.bakery.path : one_of(all);
    }
    void make(const fs::path& file) {
        std::error_code error;
        fs::create_directories(file.parent_path(), error);
        const std::string text = "text " + std::to_string(++m_made) + "\n";
        const int handle = ::open(file.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
        if (handle < 0) return;
        if (::write(handle, text.data(), text.size()) == static_cast<ssize_t>(text.size())) m_texts.push_back(text);
        ::close(handle);
    }
    void lose(const fs::path& file) {
        if (file == m_desk.bakery.path) return; // nothing is left, and the project stays
        const auto text = platform::read_file(file);
        std::error_code error;
        if (fs::remove(file, error) && text) std::erase(m_texts, *text);
    }
    void disk() {
        static constexpr std::array<std::string_view, 6> kNames = {"new.txt", "main.py", "shop", "x", "list.txt", "a"};
        static constexpr std::array<std::string_view, 5> kRules = {"*.txt\n", "shop/\n", "/web\n!cart.js\n", "", "**/build\n"};
        const fs::path one = any(true);
        const fs::path other = any(true).parent_path() / one_of(kNames);
        switch (number(0, 6)) {
        case 0: case 1: say("makes " + other.filename().string()); return make(other);
        case 2: case 3:
            say("moves " + one.filename().string());
            if (one != m_desk.bakery.path) (void)::renameat2(AT_FDCWD, one.c_str(), AT_FDCWD, other.c_str(), RENAME_NOREPLACE);
            return;
        case 4: {
            const fs::path file = any(false);
            say("deletes " + file.filename().string());
            return lose(file);
        }
        case 5: say("empties a folder"); return empty(one);
        default: say("rules"); std::ofstream(m_desk.bakery.path / ".gitignore") << one_of(kRules); return;
        }
    }
    void empty(const fs::path& folder) {
        std::error_code error;
        if (folder == m_desk.bakery.path || !fs::is_directory(folder, error)) return;
        std::vector<fs::path> inside = {folder};
        for (auto at = fs::recursive_directory_iterator(folder, error); !error && at != fs::recursive_directory_iterator(); at.increment(error)) inside.push_back(at->path());
        // From the inside out. A folder that got a new file meanwhile stays.
        std::ranges::sort(inside, std::ranges::greater());
        for (const fs::path& one : inside) {
            if (!fs::is_directory(one, error)) lose(one);
            else fs::remove(one, error);
        }
    }

    std::mt19937 m_random;
    Desk& m_desk;
    std::vector<std::string> m_texts;
    int m_made = 0;
    std::string m_said;
};

void play(unsigned seed, int steps) {
    const NoPrograms no_programs;
    Desk desk;
    Monkey monkey(seed, desk);
    desk.open();
    if (!desk.stage->works()) return;
    std::string story;
    for (int step = 0; step < steps; ++step) {
        story = (story + ", " + monkey.act());
        if (story.size() > 900) story.erase(0, story.size() - 900);
        if (step % 10 != 9 && step + 1 != steps) continue;
        INFO("seed ", seed, ", step ", step, ": ...", story);
        const std::string wrong = monkey.trouble();
        REQUIRE_MESSAGE(wrong.empty(), wrong);
        if (step % 50 == 49) REQUIRE(test::soon([&] { return desk.stage->draw(), monkey.tree_is_right(); }));
    }
}

} // namespace

TEST_CASE("whatever is clicked, typed and dragged in the tree, no file is lost") {
    for (unsigned seed = 1; seed <= 2; ++seed) play(seed, 100);
}

// guoi_project_tests --no-skip -tc="monkeys in the tree*" ; MONKEYS=1000 starts at that seed.
TEST_CASE("monkeys in the tree of files" * doctest::skip()) {
    const char* const first = std::getenv("MONKEYS");
    const unsigned from = first ? static_cast<unsigned>(std::atoi(first)) : 100;
    for (unsigned seed = from; seed < from + 20; ++seed) play(seed, 600);
}
