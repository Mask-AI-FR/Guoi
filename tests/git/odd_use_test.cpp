// Somebody who clicks and presses everything in any order, while a terminal and
// another editor change the same files. Nothing may break, and no line that was
// ever typed may be lost: it is in a file, in a commit or in the trash.
//   GUOI_ODD_USE="1000 7" guoi_git_tests -tc="*in any order*"
// is a longer run: a thousand steps, and another order for each second number. With
// a third number it looks for lost lines after every step, which shows the guilty one.
#include "bakery.hpp"
#include "git/branch_menu.hpp"
#include "git/diff_view.hpp"
#include "open_folder.hpp"

#include <random>
#include <set>

using namespace guoi;
using namespace guoi::git;

namespace {

struct Plan {
    int steps = 30; // each starts Git a few times, which takes a while on a busy computer
    std::vector<unsigned> seeds = {1, 2};
    bool tells_story = false;
    bool looks_often = false;
};

Plan plan() {
    const char* wanted = std::getenv("GUOI_ODD_USE");
    if (!wanted) return {};
    char* rest = nullptr;
    const long steps = std::strtol(wanted, &rest, 10);
    const unsigned long seed = std::strtoul(rest, &rest, 10);
    return {static_cast<int>(steps), {static_cast<unsigned>(seed)}, true, *rest != '\0'};
}

class Somebody {
public:
    Somebody(const Sandbox& box, std::string root, unsigned seed)
        : m_box(box), m_root(std::move(root)), m_dice(seed), m_repositories(m_root, [] { platform::repaint(); }),
          m_changes(m_repositories, [this](const std::string& path) { show(path); }),
          m_stage([this](bamboo::Ui& ui) { return window(ui); }, 1000, 600) {
        look::close_overlays();
        rest();
    }
    [[nodiscard]] bool works() const { return m_stage.works(); }

    // More branches than usual: the job is this list of what somebody does, and how often.
    void do_something() {
        const int what = number(100);
        if (what < 16) click_something_useful();
        else if (what < 30) click_a_word(false);
        else if (what < 35) click_a_word(true);
        else if (what < 40) m_stage.click(static_cast<float>(number(1000)), static_cast<float>(number(600)));
        else if (what < 54) press_a_key();
        else if (what < 57) m_stage.type(number(2) == 0 ? "Round the prices" : "cake");
        else if (what < 66) commit();
        else if (what < 76) undo_a_file();
        else if (what < 88) work_in_another_editor();
        else if (what < 91) solve_conflicts();
        else work_in_a_terminal();
        if (number(3) == 0) rest();
        if (number(6) == 0) m_stage.wait(1);
    }
    // Every line that was typed and cannot be found anywhere.
    [[nodiscard]] std::vector<std::string> lost() const {
        std::string all = Sandbox::git(m_root, {"log", "--all", "--reflog", "-m", "-p", "--format=%s"}) + Sandbox::git(m_root, {"diff", "--cached"});
        for (const fs::path& place : {fs::path(m_root), m_box.path / "data/Trash/files"}) {
            std::error_code error;
            for (fs::recursive_directory_iterator at(place, error), end; at != end; at.increment(error)) {
                if (at->path().filename() == ".git") at.disable_recursion_pending();
                else if (at->is_regular_file()) all += Sandbox::read(at->path());
            }
        }
        std::vector<std::string> out;
        for (const std::string& line : m_typed) {
            if (all.find(line) == std::string::npos) out.push_back(line);
        }
        return out;
    }
    [[nodiscard]] bool at_rest() {
        rest();
        return !m_repositories.current() || !m_repositories.current()->working();
    }
    [[nodiscard]] std::string words() const { return m_stage.words(); }
    // What happened from the moment a line was typed.
    [[nodiscard]] std::string steps_since(const std::string& line) const {
        constexpr std::ptrdiff_t kShown = 60;
        const auto typed = std::find_if(m_steps.begin(), m_steps.end(), [&line](const std::string& step) { return step.find(line) != std::string::npos; });
        std::string out;
        for (auto step = typed; step != m_steps.end() && step - typed < kShown; ++step) out += *step + "\n";
        return out;
    }
    // What all the clicking came to, to see that a run reached the places that matter.
    [[nodiscard]] std::string story() {
        std::string out = std::to_string(m_typed.size()) + " lines typed, " + std::to_string(m_box.trash().size()) + " files in the trash";
        for (const char* what : {"commit:", "commit (merge):", "merge ", "checkout:", "reset:", "pull", "rebase (finish)", "cherry-pick", "revert"}) {
            const std::string log = Sandbox::git(m_root, {"reflog", "--format=%gs"});
            int times = 0;
            for (std::size_t at = log.find(what); at != std::string::npos; at = log.find(what, at + 1)) ++times;
            out += ", " + std::to_string(times) + " times \"" + what + "\"";
        }
        return out;
    }

private:
    int number(int below) { return static_cast<int>(m_dice() % static_cast<unsigned>(below)); }
    template <class List> const auto& one_of(const List& list) { return list[static_cast<std::size_t>(number(static_cast<int>(std::size(list))))]; }

    void rest() {
        platform::settle();
        m_stage.draw();
    }
    void show(const std::string& path) {
        m_changes.set_shown(path);
        if (m_difference && m_difference->path() == path) return m_difference->focus();
        if (const auto repository = m_repositories.of(path)) m_difference = std::make_unique<DiffView>(repository, path, [](const std::string&, int) {});
    }
    bamboo::Element window(bamboo::Ui& ui) {
        using bamboo::div;
        using bamboo::px;
        bamboo::Element page = div().flex_row().size_full();
        page.child(div().flex_col().w(px(260)).shrink(0).px(8).py(10).child(m_changes.build(ui)));
        page.child(div().flex_col().grow().min_w(px(0)).child(m_difference ? m_difference->build(ui) : div()));
        return div().size_full().child(std::move(page)).child(look::overlays(ui));
    }

    void click_a_word(bool right) {
        const std::string all = m_stage.words();
        std::vector<std::string> lines;
        for (std::size_t at = 0; at < all.size();) {
            const std::size_t end = std::min(all.find('\n', at), all.size());
            if (end > at) lines.push_back(all.substr(at, end - at));
            at = end + 1;
        }
        if (lines.empty()) return;
        const std::string& words = one_of(lines);
        if (!right) return static_cast<void>(click(words));
        note("right click " + words);
        m_stage.right_click(words);
    }
    void note(std::string step) { m_steps.push_back(std::move(step)); }
    bool click(const std::string& words) {
        const bool there = m_stage.click(words);
        if (there) note("click " + words);
        return there;
    }
    void press(int key, int mods = 0) {
        note("press " + std::to_string(key) + " with " + std::to_string(mods));
        m_stage.press(key, mods);
    }
    void click_something_useful() {
        static const char* kUseful[] = {"Commit", "Undo changes", "Move to the trash", "Bring back", "Give up", "Finish the merge", "Finish", "Push", "Push as new branch", "Get new commits", "New branch", "Go on", "Cancel"};
        click(one_of(kUseful));
    }
    void commit() {
        if (click("What did you change?")) m_stage.type("Round the prices");
        press(keys::kEnter, keys::kCtrl);
    }
    void undo_a_file() {
        static const char* kNames[] = {"README.md", "prices.py", "orders.py", "new one.txt", "list.txt"};
        if (!click(one_of(kNames))) return;
        press(keys::kDelete);
        if (number(4) != 0) press(keys::kEnter); // the answer of the question
    }
    void press_a_key() {
        struct Key {
            int key;
            int mods = 0;
        };
        static const Key kKeys[] = {{keys::kEnter}, {keys::kEnter}, {keys::kEnter, keys::kCtrl}, {keys::kEscape}, {keys::kTab}, {keys::kTab, keys::kShift}, {keys::kUp}, {keys::kDown}, {keys::kDown},
                                    {keys::kPageDown}, {keys::kPageUp}, {keys::kHome}, {keys::kEnd}, {keys::kDelete}, {keys::kDelete}, {' '}, {keys::kF1 + 6}, {keys::kF1 + 6, keys::kShift}, {keys::kLeft}, {keys::kRight}};
        const Key& key = one_of(kKeys);
        press(key.key, key.mods);
        if (number(12) == 0 && m_repositories.current()) open_branch_menu(m_repositories.current(), 300, 200, [] {});
    }
    // Only ever adds a line, so whoever misses one later knows who took it. Not
    // while a file is put back: between the copy in the trash and what Git writes
    // are two or three milliseconds, and a line that lands there would be lost.
    void work_in_another_editor() {
        if (m_repositories.current() && m_repositories.current()->working()) rest();
        static const std::string kFiles[] = {"README.md", "shop/prices.py", "shop/orders.py", "shop/new one.txt", "caf\u00e9.md", "deep/er/list.txt"};
        const fs::path file = fs::path(m_root) / one_of(kFiles);
        const std::string line = "typed line " + std::to_string(m_typed.size()) + " of " + std::to_string(m_dice());
        const std::string before = fs::exists(file) ? Sandbox::read(file) : std::string();
        Sandbox::write(file, number(2) == 0 ? before + line + "\n" : line + "\n" + before);
        m_typed.insert(line);
        note("editor: " + line + " in " + file.string().substr(m_root.size() + 1));
        m_repositories.refresh();
    }
    // Takes out the lines Git put around both versions, and keeps everything else.
    void solve_conflicts() {
        if (m_repositories.current() && m_repositories.current()->working()) rest();
        for (const char* name : {"README.md", "shop/README.md", "shop/prices.py", "shop/orders.py"}) {
            const fs::path file = fs::path(m_root) / name;
            const std::string before = fs::exists(file) ? Sandbox::read(file) : std::string();
            if (before.find("<<<<<<< ") == std::string::npos) continue;
            std::string after;
            for (std::size_t at = 0; at < before.size();) {
                const std::size_t end = std::min(before.find('\n', at), before.size() - 1) + 1;
                const std::string line = before.substr(at, end - at);
                if (!line.starts_with("<<<<<<< ") && !line.starts_with("=======") && !line.starts_with(">>>>>>> ")) after += line;
                at = end;
            }
            Sandbox::write(file, after);
            note("editor: solved " + file.string().substr(m_root.size() + 1));
        }
        m_repositories.refresh();
    }
    // Not while Guoi writes: when two Gits write in the same milliseconds, a line can
    // get lost without any Guoi. `git merge` puts unsaved work aside for a moment, and
    // gives up putting it back when the other one holds the lock.
    void work_in_a_terminal() {
        if (m_repositories.current() && m_repositories.current()->working()) rest();
        static const std::vector<std::string> kCommands[] = {
            {"add", "--all"}, {"add", "--intent-to-add", "."}, {"commit", "--all", "--message", "From the terminal"}, {"merge", "cake"}, {"merge", "main"}, {"switch", "cake"}, {"switch", "main"}, {"reset", "--quiet"},
            {"mv", "README.md", "shop/README.md"}, {"rm", "--cached", "README.md"}, {"rebase", "cake"}, {"rebase", "main"}, {"cherry-pick", "cake"}, {"cherry-pick", "cake~1", "cake"}, {"cherry-pick", "main~1", "main"},
            {"revert", "--no-edit", "HEAD"}, {"revert", "--no-edit", "HEAD", "HEAD~1"}, {"stash"}, {"stash", "pop"}};
        const std::vector<std::string>& words = one_of(kCommands);
        const auto reply = Sandbox::attempt(m_root, words); // many of these make no sense at the moment
        note("terminal: git " + words.front() + " " + words.back() + (reply.code == 0 ? "" : ", refused"));
        m_repositories.refresh();
    }

    const Sandbox& m_box;
    std::string m_root;
    std::mt19937 m_dice;
    std::vector<std::string> m_steps;
    std::set<std::string> m_typed;
    Repositories m_repositories;
    ChangesView m_changes;
    std::unique_ptr<DiffView> m_difference;
    test::Stage m_stage;
};

// The bakery with a server and a branch that changed the same lines.
std::string make_shop(const Sandbox& box) {
    const std::string root = make_bakery(box);
    const std::string server = (box.path / "server.git").string();
    Sandbox::commit_all(root, "Round the prices");
    Sandbox::git(box.path, {"init", "--quiet", "--bare", server});
    Sandbox::git(root, {"remote", "add", "origin", server});
    Sandbox::git(root, {"push", "--quiet", "--set-upstream", "origin", "main"});
    Sandbox::git(root, {"switch", "--quiet", "--create", "cake"});
    Sandbox::write(root + "/README.md", "# Bakery with cake\n");
    Sandbox::commit_all(root, "Sell cake");
    Sandbox::git(root, {"switch", "--quiet", "main"});
    Sandbox::write(root + "/README.md", "# Bakery with bread\n");
    Sandbox::commit_all(root, "Sell bread");
    return root;
}

} // namespace

TEST_CASE("used in any order, nothing breaks and no typed line is lost") {
    const Plan wanted = plan();
    for (const unsigned seed : wanted.seeds) {
        CAPTURE(seed);
        const Sandbox box;
        Somebody somebody(box, make_shop(box), seed);
        if (!somebody.works()) return;
        std::vector<std::string> lost;
        for (int i = 0; i < wanted.steps && lost.empty(); ++i) {
            somebody.do_something();
            if (wanted.looks_often) lost = somebody.lost();
        }
        CHECK(somebody.at_rest());
        if (wanted.tells_story) MESSAGE(somebody.story());
        if (lost.empty()) lost = somebody.lost();
        CHECK_MESSAGE(lost.empty(), lost.size(), " lines are gone. Since the first was typed:\n", lost.empty() ? std::string() : somebody.steps_since(lost.front()));
    }
}
