// The Git side alone in a window: guoi_git_trial <folder>. The list of changes
// on the left, the difference beside it, the branch at the bottom.
#include "git/branch_menu.hpp"
#include "git/changes_view.hpp"
#include "git/diff_view.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "support/trial.hpp"

#include <cstdlib>
#include <memory>
#include <string_view>

using namespace guoi;
using bamboo::div;
using bamboo::px;

namespace {

struct Page {
    git::Repositories repositories;
    git::ChangesView changes;
    std::unique_ptr<git::DiffView> difference;

    explicit Page(const std::string& folder) : repositories(folder, [] { platform::repaint(); }), changes(repositories, [this](const std::string& path) { show(path); }) {
        changes.on_open_file([](const std::string& path) { look::say("Open " + path); });
    }

    void show(const std::string& path) {
        const auto repository = repositories.of(path);
        if (!repository) return;
        if (difference && difference->path() == path) return difference->focus();
        difference = std::make_unique<git::DiffView>(repository, path, [](const std::string& file, int line) { look::say(file + ", line " + std::to_string(line + 1)); });
        changes.set_shown(path);
    }

    bamboo::Element foot(bamboo::Ui& ui) {
        const auto current = repositories.current();
        bamboo::Element out = div().flex_row().items_center().h(px(26)).shrink(0).px(8);
        if (!current) return out;
        const std::string words = current->working() ? current->doing() : current->status().branch;
        const float y = ui.height() - 30;
        return out.child(look::button(ui, {.words = words, .icon = "BranchFork2", .click = [current, y] { git::open_branch_menu(current, 8, y); }, .small = true}));
    }

    bamboo::Element build(bamboo::Ui& ui) {
        bamboo::Element side = div().flex_col().w(px(240)).shrink(0).min_h(px(0)).px(8).py(10).child(changes.build(ui));
        bamboo::Element right = div().flex_col().grow().min_w(px(0)).min_h(px(0)).bg(look::tokens().slab);
        if (difference) right.child(difference->build(ui));
        bamboo::Element middle = div().flex_row().grow().min_h(px(0)).child(std::move(side)).child(std::move(right));
        return div().flex_col().grow().min_h(px(0)).child(std::move(middle)).child(foot(ui));
    }
};

} // namespace

int main(int argc, char** argv) {
    std::unique_ptr<Page> page;
    return test::run_trial({.build = [&](bamboo::Ui& ui) {
                                // GUOI_LIGHT=1 opens it in light colours.
                                if (const char* light = std::getenv("GUOI_LIGHT"); light && std::string_view(light) == "1") look::choose(look::Shade::light, look::Accent::green);
                                if (!page) page = std::make_unique<Page>(argc > 1 ? argv[1] : ".");
                                return page->build(ui);
                            },
                            .commands = [&] { return page ? page->changes.commands() : std::vector<keys::Command>{}; }});
}
