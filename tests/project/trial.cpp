// The tree and the search alone in a window: guoi_project_trial <folder> [words]
// The words are what F6 searches for.
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "project/files_view.hpp"
#include "project/search_view.hpp"
#include "support/trial.hpp"

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace guoi;
using bamboo::Element;
using bamboo::div;
using bamboo::px;

namespace {

// What the window would do is only written down on the right.
struct Desk {
    std::vector<std::string> notes;
    std::unique_ptr<project::Index> index;
    std::unique_ptr<project::FilesView> files;
    std::unique_ptr<project::SearchView> search;
    std::string words;
    bool searching = false;

    void note(const std::string& line) {
        notes.push_back(line);
        platform::repaint();
    }

    explicit Desk(const std::string& folder) {
        index = std::make_unique<project::Index>(folder, [](const std::vector<std::string>&) { platform::repaint(); });
        project::FilesView::Hooks hooks;
        hooks.open = [this](const std::string& path) {
            note("open " + path);
            files->show(path);
        };
        hooks.moved = [this](const std::string& from, const std::string& to) { note("moved " + from + " to " + to); };
        hooks.deleted = [this](const std::string& path) { note("deleted " + path); };
        hooks.open_terminal = [this](const std::string& path) { note("terminal in " + path); };
        hooks.badge = [](const std::string& path) -> std::optional<project::FilesView::Badge> {
            if (path.ends_with("orders.py")) return project::FilesView::Badge{4, 1, false};
            if (path.ends_with("prices.py")) return project::FilesView::Badge{3, 2, false};
            if (path.ends_with("notes.txt")) return project::FilesView::Badge{0, 0, true};
            return std::nullopt;
        };
        files = std::make_unique<project::FilesView>(*index, hooks);
        search = std::make_unique<project::SearchView>(
            *index, project::SearchView::Hooks{
                        [this](const std::string& path, text::Range range) { note("go to " + path + ":" + std::to_string(range.start.line + 1)); },
                        [](const std::string&) { return std::nullopt; },
                        [](const std::string&, const std::vector<std::pair<text::Range, std::string>>&) { return false; }});
    }

    Element build(bamboo::Ui& ui) {
        Element side = div().flex_col().w(px(250)).shrink(0).min_h(px(0)).px(8).pt(8).pb(8);
        side.child(searching ? search->build(ui) : files->build(ui));
        Element right = div().flex_col().grow().p(14).gap(4).bg(look::tokens().slab).min_w(px(0));
        for (const std::string& one : notes) right.child(look::label(one, look::tokens().soft));
        return div().flex_row().grow().min_h(px(0)).child(std::move(side)).child(std::move(right));
    }

    std::vector<keys::Command> commands() {
        return {{"files", "Files", keys::chords({"Ctrl+E", "F5"}), [this] { searching = false; platform::repaint(); }, {}, keys::Focus::everywhere},
                {"search", "Search", keys::chords({"Ctrl+Shift+F", "F6"}), [this] { searching = true; search->start(words); platform::repaint(); }, {},
                 keys::Focus::everywhere},
                {"new", "New file", keys::chords({"Ctrl+N", "F8"}), [this] { files->new_file(); }, {}, keys::Focus::everywhere},
                {"folder", "New folder", keys::chords({"F9"}), [this] { files->new_folder(); }, {}, keys::Focus::everywhere},
                {"light", "Light", keys::chords({"Ctrl+L", "F7"}), [] { look::choose(look::Shade::light, look::Accent::green); platform::repaint(); }, {},
                 keys::Focus::everywhere}};
    }
};

} // namespace

int main(int count, char** words) {
    Desk desk(count > 1 ? words[1] : std::filesystem::current_path().string());
    if (count > 2) desk.words = words[2];
    return test::run_trial({[&desk](bamboo::Ui& ui) { return desk.build(ui); }, [&desk] { return desk.commands(); }, {}});
}
