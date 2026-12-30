#include "window/welcome.hpp"

#include "look/widgets.hpp"
#include "platform/files.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

namespace guoi::window {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr float kWidth = 340;
constexpr std::size_t kFolders = 6;

struct Hint {
    std::string_view command;
    std::string_view words;
};
constexpr Hint kFind{"go.anything", "Find a file, some text, a command"};
constexpr Hint kTerminal{"view.terminal", "Show or hide the terminal"};
constexpr std::array<Hint, 3> kWithFolder = {kFind, kTerminal, {"run.start", "Run the project"}};
constexpr std::array<Hint, 3> kWithoutFolder = {kFind, kTerminal, {"settings.open", "Settings"}};

Element hint_line(const std::string& keys, std::string_view words) {
    Element out = div().flex_row().items_center().gap(10).h(px(look::kRow)).shrink(0);
    // The keys end at one line and the words begin at one.
    out.child(div().flex_row().justify_end().min_w(px(52)).shrink(0).child(look::key_cap(keys)));
    return out.child(look::label(words, tokens().soft));
}

Element hints(const ShownKeys& keys, const std::array<Hint, 3>& all) {
    Element out = div().flex_col().shrink(0);
    for (const Hint& hint : all) {
        if (const std::string own = keys.of(hint.command); !own.empty()) out.child(hint_line(own, hint.words));
    }
    return out;
}

Element folders_before(Ui& ui, const Welcome& welcome) {
    Element out = div().flex_col().shrink(0);
    for (std::size_t i = 0; i < std::min(kFolders, welcome.folders.size()); ++i) {
        const std::filesystem::path folder = welcome.folders[i];
        look::Row row;
        row.words = folder.filename().string();
        row.icon = "Folder";
        row.place = platform::shown(folder.parent_path());
        row.strong = true;
        row.click = [open = welcome.open_folder, path = folder.string()] { open(path); };
        out.child(look::row(ui, row));
    }
    return out;
}

Element middle_of_page(Element inside) {
    // A little above the middle, where the eye looks for the middle.
    Element out = div().flex_col().grow().items_center();
    out.child(div().grow(2)).child(std::move(inside)).child(div().grow(3));
    return out;
}

} // namespace

Element welcome_page(Ui& ui, const Welcome& welcome) {
    Element column = div().flex_col().w(px(kWidth)).shrink(0).gap(22);
    Element name = div().flex_row().items_center().justify_center().gap(14);
    name.child(look::logo(52)).child(look::label("Guoi", tokens().text, 28).font_weight(bamboo::FontWeight::SemiBold));
    column.child(std::move(name));
    Element buttons = div().flex_row().justify_center().gap(8);
    buttons.child(look::button(ui, {.words = "Open a folder", .icon = "FolderOpen", .main = true, .click = welcome.open}));
    buttons.child(look::button(ui, {.words = "New file", .icon = "FileAdd", .click = welcome.new_file}));
    column.child(std::move(buttons));
    if (!welcome.folders.empty()) column.child(folders_before(ui, welcome));
    column.child(div().flex_row().justify_center().child(hints(welcome.keys, kWithoutFolder)));
    return middle_of_page(std::move(column));
}

Element no_file_page(const ShownKeys& keys) { return middle_of_page(hints(keys, kWithFolder)); }

} // namespace guoi::window
