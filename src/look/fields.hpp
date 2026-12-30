// Keys that belong to a text field although bamboui would use them itself.
// Only overlays() uses it: there every key press of the window comes by.
#pragma once

#include <bamboo/core/app.hpp>

namespace guoi::look {

// A key press while a field has the keyboard. True = the field used it.
[[nodiscard]] bool key_in_field(const bamboo::Ui& ui, int key, int mods);

} // namespace guoi::look
