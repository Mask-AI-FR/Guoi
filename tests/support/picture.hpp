// Draws a view without a window and saves it as a picture to look at. Mouse
// input works; there is no keyboard and no focus.
#pragma once

#include <bamboo/core/app.hpp>

#include <functional>
#include <string>
#include <vector>

namespace guoi::test {

struct Click {
    float x = 0;
    float y = 0;
};

// False when this computer has no graphics driver to draw with. Five parameters:
// most callers leave out the last one.
bool save_picture(const std::string& path, int width, int height,
                  const std::function<bamboo::Element(bamboo::Ui&)>& build, const std::vector<Click>& clicks = {});

} // namespace guoi::test
