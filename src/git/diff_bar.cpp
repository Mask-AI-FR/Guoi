#include "git/diff_bar.hpp"

#include "git/plain_words.hpp"
#include "look/widgets.hpp"

#include <filesystem>

namespace guoi::git {

namespace {

using bamboo::Element;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr float kWords = 12.5f;

std::string where(const DiffBar& bar) {
    if (!bar.repository) return {};
    const std::string folder = std::filesystem::path(bar.path).parent_path().string();
    const std::string& root = bar.repository->root();
    std::string out = folder.size() > root.size() ? "in " + printable(folder.substr(root.size() + 1)) : std::string();
    const auto add = [&out](const std::string& words) { out += (out.empty() ? "" : ", ") + words; };
    if (!bar.change) return out;
    if (bar.change->what == What::added) add("new");
    if (bar.change->what == What::deleted) add("deleted");
    if (bar.change->what == What::renamed) add("was " + file_name(bar.change->from));
    return out;
}

Element name_with_sign(std::string_view sign, bamboo::Color colour, const std::string& name) {
    Element out = div().flex_row().items_center().gap(6).shrink(0);
    out.child(look::label(sign, colour, kWords).font_family(look::kCodeFont));
    return out.child(look::label(name, tokens().soft, kWords));
}

std::string words_for_undo(const FileChange& change) {
    if (change.what == What::deleted) return "Bring back";
    return change.what == What::added ? "Move to the trash" : "Undo changes";
}

} // namespace

Element diff_bar(bamboo::Ui& ui, const DiffBar& bar) {
    Element row = div().flex_row().items_center().gap(8).h(px(look::kTabBar - 1)).pl(16).pr(10).shrink(0);
    row.child(look::file_icon(file_name(bar.path), 16));
    row.child(look::label(file_name(bar.path), tokens().text).shrink(0));
    row.child(div().flex_row().min_w(px(0)).grow().child(look::label(where(bar), tokens().faint, kWords)));
    if (!bar.repository && !bar.side_by_side) {
        row.child(name_with_sign("\u2212", tokens().removed_sign, bar.before_name)).child(div().w(px(6)).shrink(0));
        row.child(name_with_sign("+", tokens().added_sign, bar.now_name)).child(div().w(px(6)).shrink(0));
    }
    if (bar.step) {
        row.child(look::icon_button(ui, "ArrowUp", "Previous change (Shift F7)", [step = bar.step] { step(-1); }));
        row.child(look::icon_button(ui, "ArrowDown", "Next change (F7)", [step = bar.step] { step(1); }));
    }
    if (bar.show_side_by_side) {
        const auto turn = [show = bar.show_side_by_side, on = bar.side_by_side] { show(!on); };
        row.child(look::icon_button(ui, "SplitHorizontal", "Side by side", turn, bar.side_by_side));
    }
    if (bar.change && bar.undo) row.child(look::button(ui, {.words = words_for_undo(*bar.change), .click = bar.undo}));
    Element out = div().flex_col().shrink(0);
    return out.child(std::move(row)).child(div().h(px(1)).shrink(0).bg(tokens().line));
}

Element column_names(const DiffBar& bar) {
    const auto name = [](std::string_view words) {
        return div().flex_row().items_center().grow().basis(px(0)).min_w(px(0)).pl(16).child(look::label(words, tokens().faint, look::kSmallText));
    };
    Element out = div().flex_col().shrink(0);
    Element row = div().flex_row().h(px(kColumnNames - 1));
    row.child(name(bar.repository ? "Last commit" : bar.before_name)).child(name(bar.repository ? "Now" : bar.now_name));
    return out.child(std::move(row)).child(div().h(px(1)).shrink(0).bg(tokens().line));
}

} // namespace guoi::git
