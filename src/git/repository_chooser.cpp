#include "git/repository_chooser.hpp"

#include "git/plain_words.hpp"
#include "look/widgets.hpp"

#include <algorithm>
#include <utility>

namespace guoi::git {

namespace {

using bamboo::Element;
using bamboo::div;
using bamboo::px;
using look::tokens;

std::string changed_words(const Repository& repository) {
    const int files = static_cast<int>(repository.status().files.size());
    return files > 0 ? count(files, "file", "files") : std::string();
}

// Two projects can have the same name; then the folder they are in tells them
// apart.
std::string name_among(const Repository& one, const std::vector<std::shared_ptr<Repository>>& all) {
    const auto same = std::count_if(all.begin(), all.end(), [&one](const auto& other) { return other->name() == one.name(); });
    if (same < 2) return printable(one.name());
    const std::string folder = one.root().substr(0, one.root().size() - one.name().size() - 1);
    return printable(one.name()) + " in " + file_name(folder);
}

// Those with changes first: that is what somebody looks for here.
std::vector<look::MenuItem> items_for(Repositories& repositories) {
    std::vector<look::MenuItem> changed;
    std::vector<look::MenuItem> clean;
    const auto current = repositories.current();
    for (const auto& one : repositories.all()) {
        look::MenuItem item{.words = name_among(*one, repositories.all()), .shortcut = changed_words(*one), .on = one == current};
        item.run = [&repositories, root = one->root()] { repositories.choose(root); };
        (one->status().files.empty() ? clean : changed).push_back(std::move(item));
    }
    if (!changed.empty() && !clean.empty()) changed.push_back({});
    changed.insert(changed.end(), std::make_move_iterator(clean.begin()), std::make_move_iterator(clean.end()));
    return changed;
}

} // namespace

Element repository_chooser(bamboo::Ui& ui, Repositories& repositories, const std::shared_ptr<bamboo::Rect>& place) {
    const auto current = repositories.current();
    look::Row row{.words = name_among(*current, repositories.all()), .icon = "Box", .note = changed_words(*current), .chosen = true};
    row.click = [&repositories, place] { look::open_menu(place->x, place->y + place->h + 4, items_for(repositories)); };
    Element out = look::row(ui, row);
    out.on_layout([place](bamboo::Rect fresh) { *place = fresh; }).cursor(bamboo::Cursor::Hand);
    look::tip(ui, out, "This folder holds " + std::to_string(repositories.all().size()) + " projects. Choose another one");
    return out.child(look::icon("ChevronDown", 13, tokens().soft).shrink(0));
}

} // namespace guoi::git
