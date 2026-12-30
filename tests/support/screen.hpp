// The one hidden drawing surface that all pictures and stages of a test
// program share: starting the graphics driver takes a second, and ending it
// while the program ends can crash inside the driver.
#pragma once

#include <bamboo/core/app.hpp>
#include <bamboo/core/embedded.hpp>

#include <functional>

namespace guoi::test {

// Draws `build` from now on. Null when this computer has no graphics driver.
[[nodiscard]] bamboo::Embedded* hidden_screen(std::function<bamboo::Element(bamboo::Ui&)> build);

} // namespace guoi::test
