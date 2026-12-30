// A monkey in the whole window: it types, clicks, saves, closes and answers, and
// plays the other programs that write into the same files. The seed decides what
// it does. What the helper threads bring in between is different each time.
#pragma once

#include "platform/files.hpp"
#include "platform/process.hpp"
#include "support/seen.hpp"
#include "whole_window.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::test {

// The monkey presses every button. Only Git can be found while it is there, so
// nothing opens a browser or a file manager for whoever runs the tests.
class OnlyGit {
public:
    explicit OnlyGit(const std::filesystem::path& folder) : m_before(std::getenv("PATH")) {
        std::filesystem::create_directories(folder);
        const std::string git = platform::find_program("git");
        if (!git.empty()) std::filesystem::create_symlink(git, folder / "git");
        ::setenv("PATH", folder.c_str(), 1);
    }
    ~OnlyGit() { ::setenv("PATH", m_before.c_str(), 1); }
    OnlyGit(const OnlyGit&) = delete;
    OnlyGit& operator=(const OnlyGit&) = delete;

private:
    std::string m_before;
};

class Monkey {
public:
    static constexpr int kWide = 1100;
    static constexpr int kHigh = 700;
    Monkey(unsigned seed, WholeWindow& window) : m_random(seed), m_window(window) {}

    // What it did since begin_again().
    struct Traces {
        bool may_have_edited = false;  // it pressed keys or clicked
        bool may_have_given_up = false; // a question offered to throw something away
        bool others_wrote = false;
    };
    void begin_again() { m_traces = {}; }
    [[nodiscard]] const Traces& traces() const { return m_traces; }
    int number(int from, int to) { return std::uniform_int_distribution<int>(from, to)(m_random); }

    // Does one thing and says which.
    std::string act() {
        struct Thing {
            std::string_view name;
            void (Monkey::*does)();
            int weight;
        };
        static constexpr std::array kThings = {
            Thing{"type", &Monkey::type, 5}, Thing{"key", &Monkey::key, 3}, Thing{"edit", &Monkey::edit, 2}, Thing{"command", &Monkey::command, 3},
            Thing{"save", &Monkey::save, 2}, Thing{"close tab", &Monkey::close_tab, 1}, Thing{"open", &Monkey::open, 2}, Thing{"click on", &Monkey::click_on_words, 3},
            Thing{"click", &Monkey::click_anywhere, 1}, Thing{"drag", &Monkey::drag, 1}, Thing{"wheel", &Monkey::wheel, 1}, Thing{"wait", &Monkey::wait, 1},
            Thing{"resize", &Monkey::resize, 1}, Thing{"look away", &Monkey::look_away, 1}, Thing{"somebody writes", &Monkey::somebody_writes, 1},
            Thing{"somebody deletes", &Monkey::somebody_deletes, 1}, Thing{"somebody moves", &Monkey::somebody_moves, 1},
            Thing{"somebody makes it odd", &Monkey::somebody_makes_it_odd, 1}, Thing{"somebody uses git", &Monkey::somebody_uses_git, 1},
        };
        m_said.clear();
        if (leaves_this_place()) return m_said;
        int all = 0;
        for (const Thing& thing : kThings) all += thing.weight;
        int left = number(0, all - 1);
        const auto chosen = std::ranges::find_if(kThings, [&left](const Thing& thing) { return (left -= thing.weight) < 0; });
        m_said = chosen->name;
        if (chosen->name.starts_with("somebody")) m_traces.others_wrote = true;
        (this->*chosen->does)();
        return m_said;
    }

private:
    template <class List>
    auto one_of(const List& list) { return list[static_cast<std::size_t>(number(0, static_cast<int>(std::size(list)) - 1))]; }
    std::string some_name() {
        static constexpr std::array<std::string_view, 7> kNames = {"main.py", "shop/orders.py", "shop/prices.py", "notes.txt", "page.html", "data.json", "windows.txt"};
        return std::string(one_of(kNames));
    }
    std::filesystem::path some_file() { return std::filesystem::path(m_window.root()) / some_name(); }
    float some_x() { return static_cast<float>(number(0, kWide - 1)); }
    float some_y() { return static_cast<float>(number(0, kHigh - 1)); }
    Stage& stage() { return m_window.stage(); }

    // Another window, real folders and the internet are no place for a monkey.
    // In the question where to save it only types a name.
    bool leaves_this_place() {
        static constexpr std::array<std::string_view, 5> kExits = {"New window", "Open a folder or a file", "Install", "Get smart help for", "Open an earlier folder"};
        for (const std::string_view exit : kExits) {
            if (!stage().shows(exit)) continue;
            stage().press(keys::kEscape);
            if (stage().shows(exit)) stage().press('W', keys::kCtrl);
            m_said = "leaves \"" + std::string(exit) + '"';
            return true;
        }
        if (!stage().shows("Save as")) return false;
        m_traces.may_have_edited = true;
        if (number(0, 2) > 0) stage().type("n" + std::to_string(number(1, 9)));
        stage().press(number(0, 3) == 0 ? keys::kEscape : keys::kEnter);
        m_said = "says where to save";
        return true;
    }
    // What the next key or click could mean while such words are on the screen.
    void keys_and_clicks() {
        static constexpr std::array<std::string_view, 6> kGiveUp = {"Do not save", "Throw away", "Take the one on disk", "Move to the trash", "Undo", "Give up"};
        m_traces.may_have_edited = true;
        if (std::ranges::any_of(kGiveUp, [this](std::string_view words) { return stage().shows(words); })) m_traces.may_have_given_up = true;
    }

    void type() {
        static constexpr std::array<std::string_view, 8> kSigns = {"(", "{", "\"", ")", " ", ":", "#", "'"};
        keys_and_clicks();
        // Every word comes once, so it can be found again.
        stage().type(number(0, 3) == 0 ? std::string(one_of(kSigns)) : "w" + std::to_string(++m_words) + ' ');
    }
    void key() {
        static constexpr std::array<int, 14> kKeys = {keys::kLeft, keys::kRight, keys::kUp, keys::kDown, keys::kHome, keys::kEnd, keys::kPageDown, keys::kBackspace,
                                                      keys::kDelete, keys::kEnter, keys::kEnter, keys::kTab, keys::kEscape, keys::kEscape};
        static constexpr std::array<int, 7> kMods = {0, 0, 0, 0, keys::kShift, keys::kCtrl, keys::kAlt};
        keys_and_clicks();
        press(one_of(kKeys), one_of(kMods));
    }
    void edit() {
        static constexpr std::array<int, 9> kKeys = {'Z', 'Z', 'Y', 'A', 'X', 'C', 'V', 'D', '/'};
        keys_and_clicks();
        press(one_of(kKeys), keys::kCtrl);
    }
    void command() {
        constexpr int kBoth = keys::kCtrl | keys::kShift;
        static constexpr std::array<std::pair<int, int>, 27> kCommands = {{
            {'N', keys::kCtrl}, {'S', kBoth}, {'S', keys::kCtrl | keys::kAlt}, {'T', kBoth}, {keys::kTab, keys::kCtrl}, {keys::kTab, kBoth},
            {'K', keys::kCtrl}, {'P', kBoth}, {'G', keys::kCtrl}, {'O', kBoth}, {keys::kLeft, keys::kAlt}, {keys::kRight, keys::kAlt},
            {'1', keys::kCtrl}, {'1', keys::kCtrl}, {'E', kBoth}, {'F', kBoth}, {'H', kBoth}, {'G', kBoth}, {'M', kBoth}, {'B', keys::kCtrl},
            {'J', keys::kCtrl}, {'J', kBoth}, {'F', keys::kCtrl}, {'H', keys::kCtrl}, {'Z', keys::kAlt}, {',', keys::kCtrl}, {' ', keys::kCtrl},
        }};
        keys_and_clicks();
        const auto [key, mods] = one_of(kCommands);
        press(key, mods);
    }
    void press(int key, int mods) {
        m_said += ' ' + keys::shown({.mods = mods, .key = key});
        stage().press(key, mods);
    }
    void save() { stage().press('S', keys::kCtrl); }
    void close_tab() { stage().press('W', keys::kCtrl); }
    void open() {
        keys_and_clicks();
        stage().press('K', keys::kCtrl);
        const std::string name = some_name();
        stage().type(std::filesystem::path(name).stem().string());
        if (number(0, 2) > 0) platform::settle();
        stage().press(keys::kEnter);
        m_said += ' ' + name;
    }
    void click_on_words() {
        const std::vector<SeenText> texts = seen_texts(bamboo::detail::frame());
        if (texts.empty()) return;
        const SeenText text = one_of(texts);
        const bamboo::Rect place = bamboo::detail::frame().node(text.id).rect;
        m_said += " \"" + text.words.substr(0, 60) + '"';
        click(place.x + place.w / 2, place.y + place.h / 2);
    }
    void click_anywhere() { click(some_x(), some_y()); }
    void click(float x, float y) {
        keys_and_clicks();
        const int how = number(0, 9);
        if (how == 0) static_cast<void>(stage().middle_click(x, y));
        else if (how <= 2) stage().right_click(x, y);
        else stage().click(x, y);
    }
    void drag() {
        keys_and_clicks();
        if (number(0, 1) == 0) {
            stage().hold_pointer(some_x(), some_y());
            stage().drag_pointer(some_x(), some_y());
            return stage().release_pointer();
        }
        if (!stage().pick_up(std::filesystem::path(some_name()).filename().string())) return;
        stage().carry_to(some_x(), some_y());
        stage().let_go();
    }
    void wheel() { static_cast<void>(stage().wheel(some_x(), some_y(), static_cast<float>(number(-5, 5)))); }
    void wait() { stage().wait(static_cast<float>(number(1, 25)) / 10); }
    void resize() { stage().resize(number(420, 1500), number(300, 1000)); }
    void look_away() {
        m_window.window().focus_changed(false);
        if (number(0, 1) == 0) platform::settle();
        m_window.window().focus_changed(true);
    }

    // What other programs do with the same files.
    void somebody_writes() {
        static const std::array<std::string, 9> kTexts = {"", "\n", "one\r\ntwo\r\n", "\xEF\xBB\xBFwith a mark\n", std::string("bin\0ary", 7), "caf\xE9 cr\xE8me\n",
                                                          std::string("\xFF\xFEh\0i\0\n\0", 8), std::string(200'000, 'x'), "def price(x):\n    return x\n"};
        const std::filesystem::path file = some_file();
        std::string text = one_of(kTexts);
        if (const auto old = platform::read_file(file); old && number(0, 1) == 0) text = "line " + std::to_string(++m_words) + "\n" + *old;
        std::error_code error;
        std::filesystem::create_directories(file.parent_path(), error);
        std::ofstream(file, std::ios::binary) << text;
        m_said += ' ' + file.filename().string();
    }
    void somebody_deletes() {
        std::error_code error;
        std::filesystem::remove_all(some_file(), error);
    }
    void somebody_moves() {
        std::error_code error;
        std::filesystem::rename(some_file(), some_file(), error);
    }
    void somebody_makes_it_odd() {
        using std::filesystem::perms;
        const std::filesystem::path file = some_file();
        std::error_code error;
        const int how = number(0, 3);
        if (how == 0) return std::filesystem::permissions(file, number(0, 1) == 0 ? perms::none : perms::owner_read, error);
        if (how == 1) return std::filesystem::permissions(file, perms::owner_read | perms::owner_write, error);
        std::filesystem::remove_all(file, error);
        if (how == 2) std::filesystem::create_directory(file, error);
        else std::filesystem::create_symlink(some_file(), file, error);
    }
    void somebody_uses_git() {
        static const std::array<std::vector<std::string>, 4> kWords = {{{"commit", "-qam", "more"}, {"checkout", "-q", "."}, {"stash", "-q"}, {"add", "-A"}}};
        std::vector<std::string> words = one_of(kWords);
        words.insert(words.begin(), {"git", "-c", "user.name=Ada Test", "-c", "user.email=ada@example.com"});
        static_cast<void>(platform::run({.words = std::move(words), .folder = m_window.root()}));
    }

    std::mt19937 m_random;
    WholeWindow& m_window;
    Traces m_traces;
    std::string m_said;
    int m_words = 0;
};

} // namespace guoi::test
