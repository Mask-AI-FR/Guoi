// Looks at real pixels: what the other tests cannot see is whether anything
// that was built is also drawn.
#include "editor/screen.hpp"
#include "editor/view.hpp"
#include "look/tokens.hpp"
#include "platform/tasks.hpp"
#include "support/picture.hpp"

#include <bamboo/platform/desktop/IconImage.hpp>
#include <doctest/doctest.h>

#include <unistd.h>

#include <filesystem>
#include <optional>

using namespace guoi;

namespace {

struct Area {
    float x = 0, y = 0, w = 0, h = 0;
};

// How many pixels of an area are far from the colour behind the code.
int drawn(const bamboo::desktop::IconBitmap& picture, const Area& area) {
    const look::Color behind = look::tokens().slab;
    int count = 0;
    for (int y = static_cast<int>(area.y); y < static_cast<int>(area.y + area.h); ++y) {
        for (int x = static_cast<int>(area.x); x < static_cast<int>(area.x + area.w); ++x) {
            const std::uint8_t* pixel = &picture.rgba[static_cast<std::size_t>(y * picture.width + x) * 4];
            const int far = std::abs(pixel[0] - behind.r) + std::abs(pixel[1] - behind.g) + std::abs(pixel[2] - behind.b);
            if (far > 60) ++count;
        }
    }
    return count;
}

std::optional<bamboo::desktop::IconBitmap> picture_of(editor::View& view) {
    look::load_fonts();
    platform::settle(); // the list of fonts reads the environment, and a graphics driver changes it while it starts
    look::choose(look::Shade::dark, look::Accent::green);
    const std::filesystem::path file = std::filesystem::temp_directory_path() / ("guoi-editor-" + std::to_string(::getpid()) + ".png");
    bamboo::desktop::IconBitmap picture;
    std::string problem;
    const bool saved = test::save_picture(file.string(), 400, 140, [&](bamboo::Ui& ui) { return view.build(ui); });
    const bool read = saved && bamboo::desktop::load_png_bitmap_file(file.string(), picture, &problem);
    std::filesystem::remove(file);
    if (!read) return std::nullopt; // no graphics driver on this computer
    return picture;
}

} // namespace

TEST_CASE("mistakes are underlined where they are, and line numbers have nothing beside them") {
    // No letter of these words reaches below the line, where the underline is.
    editor::Document document(text::Text("one sense\n\n\n\n"));
    syntax::Syntax syntax(syntax::plain_text(), [] {});
    editor::View view("picture", document, syntax);
    view.set_marks({{{{0, 4}, {0, 9}}, editor::Mark::Level::error, "", "", ""}});
    const auto picture = picture_of(view);
    if (!picture) {
        MESSAGE("nothing can be drawn here");
        return;
    }
    const editor::Sizes sizes = editor::sizes_for(13, 5);
    const float line = editor::Screen::kTop + sizes.row - 3;
    CHECK(drawn(*picture, {sizes.text + 4 * sizes.cell, line, 5 * sizes.cell, 3}) > 20);
    CHECK(drawn(*picture, {sizes.text, line, 3 * sizes.cell, 3}) == 0);
    CHECK(drawn(*picture, {0, 0, sizes.numbers - 2 * sizes.cell, 110}) == 0);
    CHECK(drawn(*picture, {sizes.numbers - sizes.cell, 0, sizes.cell, 110}) > 40);
}
