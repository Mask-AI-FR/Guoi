#include "support/picture.hpp"

#include "platform/tasks.hpp"
#include "support/screen.hpp"

#include <bamboo/platform/desktop/IconImage.hpp>

#include <cstdint>
#include <cstdlib>
#include <fstream>

namespace guoi::test {

namespace {

// Without a graphics driver, as on the computers of GitHub, everything is still
// built and laid out, but the picture is whatever was in the memory before. So
// one colour is drawn first, to see whether it arrives.
bool colours_arrive() {
    constexpr bamboo::Color kColour{40, 160, 220};
    constexpr int kSide = 32;
    bamboo::Embedded* const screen = hidden_screen([](bamboo::Ui&) {
        return bamboo::div().w(bamboo::px(kSide)).h(bamboo::px(kSide)).bg(kColour);
    });
    if (!screen) return false;
    screen->invalidate();
    const std::vector<std::uint8_t> picture = screen->render(kSide, kSide);
    for (std::size_t at = 0; at + 3 < picture.size(); at += 4) {
        const int far = std::abs(picture[at] - kColour.r) + std::abs(picture[at + 1] - kColour.g) + std::abs(picture[at + 2] - kColour.b);
        if (far > 12) return false;
    }
    return !picture.empty();
}

} // namespace

bool save_picture(const std::string& path, int width, int height,
                  const std::function<bamboo::Element(bamboo::Ui&)>& build, const std::vector<Click>& clicks) {
    static const bool draws = colours_arrive();
    if (!draws) return false;
    bamboo::Embedded* const screen = hidden_screen(build);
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
