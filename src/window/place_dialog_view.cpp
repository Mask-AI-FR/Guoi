// How the "where?" dialog looks. What it does is in place_dialog.cpp.
#include "window/place_dialog.hpp"

#include "look/floating.hpp"
#include "look/keyboard.hpp"
#include "platform/files.hpp"

#include <algorithm>
#include <filesystem>
#include <utility>

namespace guoi::window {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr const char* kField = "place dialog path";
constexpr float kWide = 640;
constexpr float kHigh = 460;
constexpr float kInside = 16;
constexpr float kPlaces = 156;
// Below this the places beside the list would leave no room for names.
constexpr float kRoomForPlaces = 480;

} // namespace

Element PlaceDialog::path_line(Ui& ui) {
    if (std::exchange(m_write, false)) {
        // A new name is there to be typed over, but not its ending.
        const std::size_t name = m_text.rfind('/') + 1;
        const std::size_t dot = m_text.rfind('.');
        const std::size_t end = dot == std::string::npos || dot <= name ? m_text.size() : dot;
        look::fill_field(ui, kField, m_text, saving() ? name : m_text.size(), saving() ? end : m_text.size());
    }
    look::Field field;
    field.key = kField;
    field.value = m_text;
    field.hint = "A folder, such as ~/Projects";
    field.change = [this](const std::string& text) { typed(text); };
    field.look_at_key = [this](int key, int mods) { return on_key(key, mods); };
    field.problem = m_content.trouble;
    Element out = div().flex_row().items_center().gap(8).shrink(0);
    out.child(look::icon_button(ui, "ArrowUp", "One folder up (Alt ↑)", [this] { go_up(); }));
    return out.child(look::field(ui, field).grow());
}

Element PlaceDialog::places_view(Ui& ui) {
    Element out = look::scroll_area("place dialog places").grow(0).w(px(kPlaces)).shrink(0);
    for (const KnownPlace& place : m_places) {
        look::Row row;
        row.words = place.words;
        row.icon = place.icon;
        row.chosen = place.path == m_typed.folder;
        row.click = [this, path = place.path] { go_into(path); };
        out.child(look::row(ui, row));
    }
    return out;
}

Element PlaceDialog::row_view(Ui& ui, int number) {
    const FolderEntry& entry = m_rows[static_cast<std::size_t>(number)];
    look::Row row;
    row.words = entry.name;
    if (entry.folder) row.icon = "Folder";
    else row.file = entry.name;
    row.strong = entry.folder;
    row.chosen = number == m_chosen;
    row.click = [this, number, file = !entry.folder] {
        choose(number);
        // While saving, a file is a name to take over, not a row to stand on.
        if (file && saving()) complete();
    };
    row.double_click = [this, number, folder = entry.folder] {
        choose(number);
        if (folder) complete();
        else finish();
    };
    return look::row(ui, row);
}

Element PlaceDialog::folder_view(Ui& ui) {
    Element out = div().flex_col().grow().min_w(px(0)).min_h(px(0));
    if (!m_content.trouble.empty()) return out.child(look::empty_state(ui, "Folder", m_content.trouble));
    if (m_rows.empty() && m_reading) return out;
    if (m_rows.empty()) return out.child(look::empty_state(ui, "Folder", m_content.entries.empty() ? "This folder is empty" : "Nothing here has this name"));
    if (std::exchange(m_reveal, false) && m_chosen >= 0) m_list.reveal(ui, static_cast<std::size_t>(m_chosen), m_rows.size());
    return out.child(m_list.build(ui, m_rows.size(), [this, &ui](std::size_t number) { return row_view(ui, static_cast<int>(number)); }));
}

Element PlaceDialog::last_line(Ui& ui) {
    look::Button main{.words = "Open", .main = true, .click = [this] { finish(); }};
    std::string words = "Tab goes into a folder, Enter opens it";
    if (saving()) {
        main.words = replaces_a_file() ? "Replace" : "Save";
        main.enabled = !m_typed.name.empty();
        words = replaces_a_file() ? m_typed.name + " exists already. Its text will be replaced." : "";
    } else if (main.enabled = can_open(); main.enabled) {
        // The name is empty for "/".
        if (const std::string name = std::filesystem::path(target()).filename().string(); !name.empty()) main.words = "Open " + name;
    }
    Element out = div().flex_row().items_center().gap(8).shrink(0);
    out.child(look::button(ui, {.words = "New folder", .icon = "FolderAdd", .click = [this] { ask_for_folder_name(); }}));
    // The warning always shows; the hint only where it can be read whole.
    const bool room = ui.width() - 32 >= kRoomForPlaces;
    out.child(look::label(room || replaces_a_file() ? words : "", replaces_a_file() ? tokens().warning : tokens().faint, look::kSmallText).grow().min_w(px(0)).pl(4));
    out.child(look::button(ui, {.words = "Cancel", .click = [this] { close(); }}));
    // A long folder name must not push the other buttons out.
    return out.child(look::button(ui, main).max_w(px(220)));
}

Element PlaceDialog::build(Ui& ui) {
    if (!std::exchange(m_placed, true)) look::hold_keyboard();
    const float width = std::min(kWide, ui.width() - 32);
    const float height = std::min(kHigh, ui.height() - 32);
    Element card = look::floating_box(width, 12).bg(tokens().frame).h(px(height)).p(kInside).gap(12);
    card.child(look::label(m_wish.title, tokens().text, 15).font_weight(bamboo::FontWeight::SemiBold).shrink(0));
    card.child(path_line(ui));
    Element middle = div().flex_row().grow().min_h(px(0)).gap(12);
    if (width >= kRoomForPlaces) middle.child(places_view(ui)).child(div().w(px(1)).shrink(0).bg(tokens().line));
    card.child(middle.child(folder_view(ui)));
    card.child(last_line(ui));

    Element out = look::catcher(ui.width(), ui.height()).bg(tokens().dim).flex_col().items_center();
    out.child(div().h(px(std::max(16.0f, (ui.height() - height) * 0.36f))).shrink(0));
    return out.child(std::move(card));
}

} // namespace guoi::window
