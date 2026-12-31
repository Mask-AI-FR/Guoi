#include "window/layout.hpp"

#include "look/tokens.hpp"

#include <algorithm>

namespace guoi::window {

namespace {

constexpr float kNarrowestSide = 172;
constexpr float kNarrowestCode = 300;
constexpr float kLowestTerminal = 96;
constexpr float kLowestCode = 120;

// The three window buttons with the space around them.
constexpr float kWindowButtons = 106;
constexpr float kRunWithWord = 96;
constexpr float kRunIcon = 62;
constexpr float kUpdateWithWord = 152;
constexpr float kUpdateIcon = 38;
constexpr float kWidestSearch = 296;
constexpr float kNarrowestSearch = 90;

// Whole words instead of the beginning of a sentence.
std::string_view words_for(float search_box) {
    if (search_box >= 240) return "Find a file, some text, a command";
    return search_box >= 130 ? "Find anything" : "Find";
}

} // namespace

Layout fitted(Layout wanted, float width, float height) {
    const float widest = std::max(kNarrowestSide, width - kNarrowestCode);
    wanted.side_width = std::clamp(wanted.side_width, kNarrowestSide, widest);
    const float around = look::kTitleBar + look::kTabBar + look::kStatusBar + kLowestCode;
    const float highest = std::max(kLowestTerminal, height - around);
    wanted.terminal_height = std::clamp(wanted.terminal_height, kLowestTerminal, highest);
    return wanted;
}

TitleRoom title_room(float window_width, const Layout& layout, bool has_update) {
    TitleRoom room;
    // The search box begins where the code does. Without the side bar it stays
    // where it usually is, so nothing jumps when somebody hides and shows it.
    room.name = layout.side ? layout.side_width : std::min(layout.side_width, kSideWidth);
    float beside_name = window_width - room.name - kWindowButtons;
    if (has_update && beside_name >= kRunIcon + kUpdateIcon + kNarrowestSearch) {
        room.show_update = true;
        room.update_word = beside_name >= kRunWithWord + kUpdateWithWord + 220;
        beside_name -= room.update_word ? kUpdateWithWord : kUpdateIcon;
    }
    const float with_word = beside_name - kRunWithWord;
    room.search_shortcut = with_word >= 280;
    room.run_word = with_word >= 200;
    const float left = room.run_word ? with_word : beside_name - kRunIcon;
    room.search = left < kNarrowestSearch ? 0 : std::min(left, kWidestSearch);
    room.search_words = words_for(room.search);
    return room;
}

} // namespace guoi::window
