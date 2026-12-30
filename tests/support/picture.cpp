#include "support/picture.hpp"

#include "platform/tasks.hpp"
#include "support/screen.hpp"

#include <bamboo/platform/desktop/IconImage.hpp>

#include <cstdint>
#include <fstream>

namespace guoi::test {

bool save_picture(const std::string& path, int width, int height,
                  const std::function<bamboo::Element(bamboo::Ui&)>& build, const std::vector<Click>& clicks) {
    bamboo::Embedded* const screen = hidden_screen(build);
    if (!screen) return false;
    const auto draw = [&] {
        screen->invalidate();
        return screen->render(width, height);
    };
    draw(); // sizes measured in the first pass are used in the second
    for (const Click& click : clicks) {
        screen->set_pointer(click.x, click.y);
        draw();
        screen->set_mouse_down(true);
        draw();
        screen->set_mouse_down(false);
        draw();
    }
    platform::settle();
    draw();
    bamboo::desktop::IconBitmap picture;
    picture.width = width;
    picture.height = height;
    picture.rgba = draw();
    std::vector<std::uint8_t> png;
    if (picture.rgba.empty() || !bamboo::desktop::encode_png_bitmap(picture, png, nullptr)) return false;
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
    return file.good();
}

} // namespace guoi::test
