// How the window is divided, and what gives way when it is small. Only
// numbers: nothing here draws.
#pragma once

#include <string_view>

namespace guoi::window {

enum class SideView { files, search, changes, problems };

inline constexpr float kSideWidth = 240;
inline constexpr float kTerminalHeight = 240;

struct Layout {
    SideView view = SideView::files;
    bool side = true;
    bool terminal = false;
    float side_width = kSideWidth;
    float terminal_height = kTerminalHeight;
};

// The same with sizes that fit into a window this big. What the user chose is
// not forgotten: a small window that grows again gets its old shape back.
[[nodiscard]] Layout fitted(Layout wanted, float width, float height);

// What the title bar has room for. The shortcut goes first, then the word on
// the Run button, then the words in the search box, last the box itself: a
// button with a magnifier stays.
struct TitleRoom {
    float name = 0;   // the first column, as wide as the side bar
    float search = 0; // the search box; 0 when only a button fits
    std::string_view search_words; // the longest that fit into it
    bool search_shortcut = true;
    bool run_word = true;
    bool show_update = false;
    bool update_word = false;
};
[[nodiscard]] TitleRoom title_room(float window_width, const Layout& layout, bool has_update = false);

} // namespace guoi::window
