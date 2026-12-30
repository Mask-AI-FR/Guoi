#include "git/changes_list.hpp"

#include "git/plain_words.hpp"
#include "look/widgets.hpp"
#include "text/columns.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <filesystem>

namespace guoi::git {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr float kTick = 14;
constexpr float kLeft = 8;

std::string folder_of(const std::string& root, const std::string& path) {
    const std::string folder = std::filesystem::path(path).parent_path().string();
    return folder.size() > root.size() ? printable(folder.substr(root.size() + 1)) : std::string();
}

// "+3 −2", or a word when numbers would not say it.
std::string note_of(const FileChange& change) {
    if (change.what == What::conflict) return "conflict";
    if (change.what == What::added) return "new";
    if (change.what == What::deleted) return "deleted";
    if (change.own_project || change.binary) return "changed";
    std::string out;
    if (change.added > 0) out = "+" + std::to_string(change.added);
    if (change.removed > 0) out += (out.empty() ? "\u2212" : " \u2212") + std::to_string(change.removed);
    if (!out.empty()) return out;
    return change.what == What::renamed ? "renamed" : "changed";
}

Element tick(const ChangesList& list, int at, bool chosen) {
    const bool fixed = !can_choose(list.status, list.status.files[static_cast<std::size_t>(at)]);
    Element box = div().flex_row().items_center().justify_center().w(px(kTick)).h(px(kTick)).rounded(4);
    if (chosen) box.bg(tokens().pick).child(look::icon("Checkmark", 11, tokens().text));
    else box.bg(tokens().slab).border(1, tokens().faint); // as an empty box in the settings
    // Wider than the box, so it is easy to hit.
    Element out = div().absolute().left(0).top(0).w(px(kLeft + kTick + 5)).h(px(look::kRow)).flex_row().items_center().pl(kLeft);
    if (fixed) box.opacity(0.5f);
    else out.on_click([flip = list.flip, at] { flip(at); }).cursor(bamboo::Cursor::Hand);
    return out.child(std::move(box));
}

float wide(std::string_view words, float size) { return bamboo::txt::api::measure(text::all_seen(words), size).width; }

// The folder is shown when there is room for some of it. Where there is not,
// the name gets all of it, and the whole path is in the tip.
struct Fit {
    bool folder = true;
    bool all = true;
};
Fit fit_of(const ChangesList& list, const std::string& name, const std::string& folder, const std::string& note) {
    constexpr float kGap = 8;
    constexpr float kIcon = 16;
    constexpr float kSome = 28; // of the folder, less says nothing
    if (list.area.w <= 0) return {};
    const float around = kLeft + kTick + 9 + kIcon + kGap + 9 + kGap + wide(note, 11.5f) + kGap;
    const float left = list.area.w - around - wide(name, look::kTextSize);
    const float needed = folder.empty() ? 0 : kGap + wide(folder, look::kSmallText);
    return {.folder = left >= std::min(needed, kGap + kSome), .all = left >= needed};
}

Element file_row(Ui& ui, const ChangesList& list, int at) {
    const FileChange& change = list.status.files[static_cast<std::size_t>(at)];
    const bool chosen = is_chosen(list.draft, list.status, change);
    const std::string name = file_name(change.path);
    const std::string folder = folder_of(list.root, change.path);
    const std::string note = note_of(change);
    const Fit fit = fit_of(list, name, folder, note);
    look::Row row{.words = name, .file = change.own_project ? std::string() : name};
    if (change.own_project) row.icon = "Folder";
    if (fit.folder) row.place = folder;
    const bool conflict = change.what == What::conflict;
    if (!conflict) row.note = note;
    row.indent = kLeft + kTick + 9;
    row.pale = !chosen; // but not too pale: it is read before it gets its tick
    row.chosen = change.path == list.shown;
    row.keyboard = list.cursor == at && ui.surface_focused(kChangesList);
    row.click = [show = list.show, at] { show(at); };
    row.menu = [menu = list.menu, at](float x, float y) { menu(at, x, y); };
    Element out = look::row(ui, row);
    if (conflict) out.child(bamboo::spacer()).child(look::label(note, tokens().warning, 11.5f).shrink(0));
    if (!fit.all) look::tip(ui, out, folder.empty() ? name : folder + "/" + name);
    return out.child(tick(list, at, chosen));
}

} // namespace

Element changes_list(Ui& ui, const ChangesList& list) {
    constexpr int kSpare = 12; // rows built above and below what is seen
    const int all = static_cast<int>(list.status.files.size());
    const float height = list.area.h > 0 ? list.area.h : ui.height();
    // Where this was scrolled to can be behind the end now: there were more files.
    const float lowest = std::max(0.0f, static_cast<float>(all) * look::kRow - height);
    const int top = static_cast<int>(std::min(ui.scroll_offset(kChangesList), lowest) / look::kRow);
    const int first = std::clamp(top - kSpare, 0, all);
    const int last = std::clamp(top + static_cast<int>(height / look::kRow) + 2 + kSpare, first, all);
    Element rows = look::scroll_area(kChangesList);
    rows.virtualized().virtual_row_height(look::kRow).virtual_overscan_rows(static_cast<float>(kSpare));
    const auto space = [](int count) { return div().h(px(static_cast<float>(count) * look::kRow)).shrink(0); };
    rows.child(space(first));
    for (int at = first; at < last; ++at) rows.child(file_row(ui, list, at));
    rows.child(space(all - last));

    Element out = look::bar_beside(std::move(rows)).key(kChangesList).focusable();
    out.on_layout(list.laid_out);
    out.on_key([press = list.press](int key, int action, int mods) { return action != 0 && press(key, mods); });
    return out;
}

} // namespace guoi::git
