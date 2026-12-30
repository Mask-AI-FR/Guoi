#include "settings/shortcuts_view.hpp"

#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "settings/shortcut_list.hpp"

#include <algorithm>

namespace guoi::settings {

namespace {

using bamboo::Element;
using bamboo::State;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr const char* kAskingPlace = "settings/asking";
constexpr float kLine = 32;

// The window keeps these, so the page looks the same when somebody comes back
// to it from another tab.
constexpr const char* kSearch = "settings/search";    // the words in the field
constexpr const char* kChosen = "settings/chosen";    // the line where the arrow keys are, -1 = none
constexpr const char* kAsking = "settings/asking_id"; // the command that waits for its new keys
constexpr const char* kTrouble = "settings/trouble";  // why the pressed keys cannot be used

void stop_asking(State& state) {
    state.erase(kAsking);
    state.erase(kTrouble);
    look::stop_taking_keys();
    platform::repaint();
}

void use(State& state, const std::vector<keys::Command>& commands, const std::string& id, const keys::Chord& chord) {
    const std::string owner = owner_of(commands, chord, id);
    stop_asking(state);
    if (owner.empty()) return give_keys(commands, id, chord);
    look::ask({.title = keys::shown(chord) + " is taken",
               .body = "It starts \"" + owner + "\" now. If you use it here, that command loses it.",
               .answers = {{.words = "Leave it there"}, {.words = "Use it here", .main = true, .click = [commands, id, chord] { give_keys(commands, id, chord); }}}});
}

void key_came(State& state, const std::vector<keys::Command>& commands, const bamboo::GlobalKeyEvent& event) {
    const std::string id = state.get_string(kAsking);
    if (event.mods == 0 && event.key == keys::kEscape) return stop_asking(state);
    if (event.mods == 0 && (event.key == keys::kBackspace || event.key == keys::kDelete)) {
        stop_asking(state);
        return take_keys_away(id);
    }
    const std::optional<keys::Chord> chord = chord_of(event);
    if (!chord) return;
    if (can_start_a_command(*chord)) return use(state, commands, id, *chord);
    state.set_string(kTrouble, "Hold Ctrl or Alt with it");
    platform::repaint();
}

void ask_for(State& state, const std::vector<keys::Command>& commands, const std::string& id) {
    state.set_string(kAsking, id);
    state.erase(kTrouble);
    look::take_keys(kAskingPlace, [&state, commands](const bamboo::GlobalKeyEvent& event) { key_came(state, commands, event); });
    platform::repaint();
}

// Instead of the keys, while new ones are asked for.
Element asking_box(State& state) {
    const std::string trouble = state.get_string(kTrouble);
    Element out = div().key(kAskingPlace).flex_row().items_center().gap(8).h(px(25)).pl(9).pr(9).rounded(7).shrink(0);
    out.bg(tokens().slab).border(1.5f, trouble.empty() ? tokens().here : tokens().error);
    out.child(look::label(trouble.empty() ? "Press the new keys" : trouble, trouble.empty() ? tokens().text : tokens().error, 12.5f));
    out.child(look::label("Backspace: none, Esc: as before", tokens().soft, look::kSmallText));
    return out.on_click_outside([&state] { stop_asking(state); });
}

Element keys_of_line(bamboo::Ui& ui, const ShortcutLine& line) {
    Element out = div().flex_row().items_center().gap(6).shrink(0);
    if (line.own) {
        Element back = div().flex_row().items_center().justify_center().w(px(22)).h(px(22)).rounded(6).press_keeps_focus();
        look::tip(ui, back, "Back to the usual keys");
        out.child(back.child(look::icon("ArrowUndo", 13, tokens().soft)).cursor(bamboo::Cursor::Hand).on_click([id = line.id] { back_to_usual(id); }));
    }
    for (const keys::Chord& chord : line.chords) out.child(look::key_cap(keys::shown(chord)));
    if (line.chords.empty()) out.child(look::label("No keys", tokens().faint, look::kSmallText));
    return out;
}

Element line_view(bamboo::Ui& ui, const std::vector<keys::Command>& commands, const ShortcutLine& line, bool chosen) {
    State& state = ui.state();
    const bool asking = state.get_string(kAsking) == line.id;
    Element out = look::row(ui, {.words = line.title, .chosen = asking, .keyboard = chosen, .strong = true,
                                 .click = [&state, commands, id = line.id] { ask_for(state, commands, id); }});
    out.h(px(kLine)).child(bamboo::spacer());
    return asking ? out.child(asking_box(state)) : out.child(keys_of_line(ui, line));
}

// Up and down go through the list while the field keeps the keyboard.
bool key_in_search(State& state, const std::vector<keys::Command>& commands, const std::vector<std::string>& ids, int key) {
    const int count = static_cast<int>(ids.size());
    const int chosen = std::min(state.get_int(kChosen, -1), count - 1);
    if (count > 0 && (key == keys::kDown || key == keys::kUp)) {
        state.set_int(kChosen, std::clamp(chosen + (key == keys::kDown ? 1 : -1), -1, count - 1));
        platform::repaint();
        return true;
    }
    if (key != keys::kEnter || chosen < 0) return false;
    ask_for(state, commands, ids[static_cast<std::size_t>(chosen)]);
    return true;
}

Element search_field(bamboo::Ui& ui, const std::vector<keys::Command>& commands, const std::vector<ShortcutLine>& lines) {
    State& state = ui.state();
    look::Field out{.key = kSearch, .value = state.get_string(kSearch), .hint = "Find a command, or keys such as Ctrl K", .icon = "Search"};
    out.clears = true;
    out.change = [&state](const std::string& text) {
        state.set_string(kSearch, text);
        state.erase(kChosen);
        platform::repaint();
    };
    std::vector<std::string> ids;
    for (const ShortcutLine& line : lines) ids.push_back(line.id);
    out.look_at_key = [&state, commands, ids](int key, int mods) { return mods == 0 && key_in_search(state, commands, ids, key); };
    return look::field(ui, out);
}

} // namespace

Element shortcuts_view(bamboo::Ui& ui, const std::vector<keys::Command>& commands) {
    const std::vector<ShortcutLine> lines = shortcut_lines(commands, ui.state().get_string(kSearch));
    Element out = div().flex_col().gap(1);
    out.child(search_field(ui, commands, lines)).child(div().h(px(6)).shrink(0));
    if (lines.empty()) return out.child(look::label("No command fits this", tokens().soft).pt(6));
    // A row has room at both sides for its surface. Its words belong under the
    // words above, so the surface reaches out of the column.
    Element list = div().flex_col().gap(1).mx(-look::kRowRoom);
    const int chosen = ui.state().get_int(kChosen, -1);
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        list.child(line_view(ui, commands, lines[static_cast<std::size_t>(i)], chosen == i));
    }
    return out.child(std::move(list));
}

} // namespace guoi::settings
