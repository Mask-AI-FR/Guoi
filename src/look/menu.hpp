// The open menu. Others open one with open_menu() from widgets.hpp.
#pragma once

#include <bamboo/core/app.hpp>

namespace guoi::look {

[[nodiscard]] bool menu_open();
void close_menu();
// A key press while the menu is open. The menu uses all of them.
void key_in_menu(int key, char32_t sign);
// The menu on screen; only while menu_open().
[[nodiscard]] bamboo::Element menu_view(bamboo::Ui& ui);

} // namespace guoi::look
