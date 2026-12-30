// The whole window with a monkey in it (monkey.hpp): what must not get lost,
// whatever it does and whatever other programs do with the same files.
#include "look/question.hpp"
#include "monkey.hpp"
#include "text/encoding.hpp"
#include "window/text_file.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

using namespace guoi;
namespace fs = std::filesystem;

namespace {

struct Seen {
    std::string path;
    std::string words;
    bool typed = false; // the disk does not have them
};
using Texts = std::map<int, Seen>; // by the number of the text

// A click can turn on that saving cuts the blanks at the ends of lines.
std::string without_blank_ends(std::string_view text) {
    std::string out;
    const auto cut = [&out](std::string_view signs) { out.erase(out.find_last_not_of(signs) + 1); };
    for (const char sign : text) {
        if (sign == '\n') cut(" \t\r");
        out += sign;
    }
    cut(" \t\r\n");
    return out;
}

Texts texts_of(test::WholeWindow& window) {
    Texts out;
    for (window::TextFile* file : window.window().texts()) out[file->number()] = {file->path(), without_blank_ends(file->text().str()), file->touched()};
    return out;
}

// Nothing when there is no text to read.
std::optional<std::string> on_disk(const fs::path& path) {
    const auto bytes = platform::read_file(path);
    if (!bytes) return std::nullopt;
    const text::Loaded loaded = text::from_bytes(*bytes);
    if (loaded.binary) return std::nullopt;
    return loaded.text.str();
}

// In the project or beside it: the settings can be opened and changed as a file too.
bool some_file_has(const fs::path& root, const std::string& words) {
    for (const fs::path& place : {root, root.parent_path() / "config"}) {
        std::error_code error;
        for (fs::recursive_directory_iterator file(place, fs::directory_options::skip_permission_denied, error), end; !error && file != end; file.increment(error)) {
            const auto text = on_disk(file->path());
            if (text && without_blank_ends(*text) == words) return true;
        }
    }
    return false;
}

bool some_text_has(const Texts& texts, const std::string& words) {
    return std::ranges::any_of(texts, [&](const auto& one) { return one.second.words == words; });
}

std::string named(const Seen& text) { return (text.path.empty() ? "a new text" : fs::path(text.path).filename().string()) + " with \"" + text.words + "\""; }

// Typed words that are nowhere any more. Empty is good, here and below.
std::string lost(const Texts& before, const Texts& now, const std::string& root) {
    for (const auto& [number, old] : before) {
        if (!old.typed || old.words.empty() || now.contains(number)) continue;
        if (!some_text_has(now, old.words) && !some_file_has(root, old.words)) return "lost: " + named(old);
    }
    return {};
}

std::string changed_by_itself(const Texts& before, const Texts& now) {
    for (const auto& [number, old] : before) {
        const auto same = now.find(number);
        if (old.typed && same != now.end() && same->second.words != old.words) return "nobody typed, and still changed: " + named(old) + " is now " + named(same->second);
    }
    return {};
}

std::string saved_but_not_on_disk(test::WholeWindow& window) {
    for (window::TextFile* file : window.window().texts()) {
        if (file->path().empty() || file->unsaved()) continue;
        // The bytes: a text with both kinds of line endings keeps them in its words.
        const auto disk = platform::read_file(file->path());
        if (!disk || text::from_bytes(*disk).binary) continue;
        const std::string here = text::to_bytes(file->text(), file->format());
        if (*disk != here) return file->path() + " counts as saved with \"" + here + "\", and the disk has \"" + *disk + "\"";
    }
    return {};
}

// The monkey may have closed a folder, and then nobody can remove what is in it.
void open_folders(const fs::path& root) {
    std::error_code error;
    for (fs::recursive_directory_iterator entry(root, error), end; !error && entry != end; entry.increment(error)) {
        std::error_code ignored;
        if (entry->symlink_status(ignored).type() == fs::file_type::directory) fs::permissions(entry->path(), fs::perms::owner_all, ignored);
    }
}

// The monkey put folders and links to nowhere in the place of some files, and
// took the rights of others. Each of these can be written again after this.
void mend_files(const fs::path& root, const Texts& texts) {
    open_folders(root);
    for (const auto& [number, text] : texts) {
        std::error_code ignored;
        if (text.path.empty()) continue;
        if (!fs::is_regular_file(text.path, ignored)) fs::remove_all(text.path, ignored);
        else fs::permissions(text.path, fs::perms::owner_read | fs::perms::owner_write, ignored);
    }
}

test::WholeWindow::Files start_files() {
    return {{"main.py", "from shop import orders\n\nprint(orders.total(3))\n"}, {"shop/orders.py", "def total(price):\n    return price * 1.2\n"},
            {"shop/prices.py", "PRICE = 3\n"}, {"notes.txt", "flour\nwater\n"}, {"page.html", "<p>bread</p>\n"}, {"data.json", "{\"oven\": 230}\n"},
            {"windows.txt", "one\r\ntwo\r\n"}, {".gitignore", "*.log\n"}};
}

class Game {
public:
    explicit Game(unsigned seed) : m_seed(seed), m_window(start_files(), test::Monkey::kWide, test::Monkey::kHigh), m_monkey(seed, m_window) {}
    ~Game() { open_folders(m_window.root()); }
    Game(const Game&) = delete;
    Game& operator=(const Game&) = delete;

    void play(int bursts) {
        if (!m_window.works()) return;
        const fs::path home = fs::path(m_window.root()).parent_path();
        const test::OnlyGit only_git(home / "programs");
        for (const char* const what : {"init", "add"}) {
            static_cast<void>(platform::run({.words = {"git", what, what == std::string_view("init") ? "-q" : "-A"}, .folder = m_window.root()}));
        }
        for (int number = 0; number < bursts; ++number) burst(number);
        if (m_seed % 2 == 0) crash(home / "state/guoi/unsaved");
        else close();
    }

private:
    // Several things in a row, without waiting for what they started.
    void burst(int number) {
        const Texts before = texts_of(m_window);
        Texts last_seen = before; // what stood in each text when it was last on the screen
        m_monkey.begin_again();
        for (int i = m_monkey.number(1, 4); i > 0; --i) {
            tell(number, m_monkey.act());
            for (auto& [text, words] : texts_of(m_window)) last_seen[text] = words;
        }
        m_window.settle();
        INFO("seed ", m_seed, ", burst ", number, ": ...", m_story);
        const Texts now = texts_of(m_window);
        const test::Monkey::Traces& traces = m_monkey.traces();
        if (!traces.may_have_given_up && !traces.others_wrote) REQUIRE(lost(last_seen, now, m_window.root()) == "");
        if (!traces.may_have_edited) REQUIRE(changed_by_itself(before, now) == "");
        look_at_disk();
    }

    void look_at_disk() {
        m_window.window().focus_changed(true);
        m_window.settle();
        REQUIRE(saved_but_not_on_disk(m_window) == "");
    }

    // The end comes in the middle of everything, a second after the last word:
    // so long the notes for a crash may take.
    void crash(const fs::path& notes) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1050));
        m_window.stage().wait(1.1f);
        m_window.settle();
        INFO("seed ", m_seed, ", after the crash: ...", m_story);
        const Texts before = texts_of(m_window);
        if (std::ranges::none_of(before, [](const auto& one) { return one.second.typed && !one.second.words.empty(); })) return;
        REQUIRE(fs::exists(notes));
        m_window.crash();
        static_cast<void>(m_window.click("Bring back"));
        const Texts now = texts_of(m_window);
        for (const auto& [number, old] : before) {
            if (!old.typed || old.words.empty() || some_text_has(now, old.words) || some_file_has(m_window.root(), old.words)) continue;
            FAIL_CHECK("gone after a crash: " << named(old));
        }
        look_at_disk();
    }

    // Somebody closes the window and wants everything saved. Then all words are
    // on the disk, and the next start has nothing to bring back.
    void close() {
        mend_files(m_window.root(), texts_of(m_window));
        for (int i = 0; i < 3; ++i) m_window.press(keys::kEscape); // whatever is open over the code
        INFO("seed ", m_seed, ", closed: ...", m_story);
        const Texts before = texts_of(m_window);
        bool over_others = false; // "Keep mine" writes over what another text here may have saved
        for (int step = 0; !m_window.window().may_close(); ++step) {
            m_window.settle();
            while (step < 200 && answer(over_others)) ++step;
            INFO("on the screen: ", m_window.stage().words());
            REQUIRE(step < 200);
        }
        for (const auto& [number, old] : before) {
            if (!old.typed || old.words.empty() || over_others || some_file_has(m_window.root(), old.words)) continue;
            FAIL_CHECK("gone after closing: " << named(old));
        }
        m_window.start_again();
        CHECK_FALSE(m_window.shows("Bring back"));
    }

    // False when nothing asks. Enter is the answer that loses nothing. No click:
    // in a small window the messages lie over the buttons for some seconds.
    bool answer(bool& over_others) {
        const bool wants_name = asks("Save as");
        if (!wants_name && !look::question_open()) return false;
        if (wants_name) m_window.type("kept" + std::to_string(++m_kept));
        over_others = over_others || asks("Keep mine");
        m_window.press(keys::kEnter);
        return true;
    }
    static bool asks(std::string_view words) {
        const std::vector<test::SeenText> texts = test::seen_texts(bamboo::detail::frame());
        return std::ranges::any_of(texts, [&](const test::SeenText& text) { return text.words == words; });
    }

    void tell(int burst, const std::string& did) {
        static const bool aloud = std::getenv("MONKEY_TALKS") != nullptr;
        if (aloud) std::fprintf(stderr, "%u/%d %s\n", m_seed, burst, did.c_str());
        m_story += ", " + did;
        if (m_story.size() > 600) m_story.erase(0, m_story.size() - 600);
    }

    unsigned m_seed;
    test::WholeWindow m_window;
    test::Monkey m_monkey;
    std::string m_story;
    int m_kept = 0; // new texts that got a name at the end
};

} // namespace

TEST_CASE("whatever happens in the window and on the disk, no typed word gets lost") {
    for (unsigned seed = 1; seed <= 4; ++seed) Game(seed).play(60);
}

// guoi_window_tests -tc="*many monkeys*" --no-skip ; MONKEYS=1000 starts at that
// seed, MONKEY_SECONDS=600 goes on that long, MONKEY_BURSTS=60 makes each life
// shorter, and MONKEY_TALKS=1 says what each one does.
TEST_CASE("a window full of many monkeys" * doctest::skip()) {
    const auto wish = [](const char* name, int usual) {
        const char* const words = std::getenv(name);
        return words ? std::atoi(words) : usual;
    };
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(wish("MONKEY_SECONDS", 60));
    unsigned seed = static_cast<unsigned>(wish("MONKEYS", 100));
    do Game(seed++).play(wish("MONKEY_BURSTS", 200));
    while (std::chrono::steady_clock::now() < end);
    std::printf("the last monkey had the seed %u\n", seed - 1);
}
