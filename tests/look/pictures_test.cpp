// Pictures of every widget, to look at. Skipped unless asked for:
//   PICTURES=<folder> guoi_look_tests --no-skip -tc="picture*"
#include "support/picture.hpp"

#include "look/file_icons.hpp"
#include "look/widget_page.hpp"
#include "platform/files.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

using namespace guoi;

namespace {

bamboo::Element whole(bamboo::Ui& ui, test::WidgetPage& page) {
    bamboo::Element root = bamboo::div().flex_col().size_full().bg(look::tokens().frame);
    return root.child(page.build(ui)).child(look::overlays(ui));
}

std::string picture_folder() {
    const char* folder = std::getenv("PICTURES");
    return folder ? folder : ".";
}

} // namespace

TEST_CASE("pictures of every widget" * doctest::skip()) {
    look::load_fonts();
    for (const look::Shade shade : {look::Shade::dark, look::Shade::light}) {
        look::choose(shade, look::Accent::green);
        test::WidgetPage page;
        const std::string name = picture_folder() + (shade == look::Shade::dark ? "/widgets-dark.png" : "/widgets-light.png");
        CHECK(test::save_picture(name, 1280, 800, [&page](bamboo::Ui& ui) { return whole(ui, page); }));
    }
    look::choose(look::Shade::dark, look::Accent::green);
}

// Every drawing of a file type once, in the order of the names: to look at
// after a new version of the icons, or of what draws them.
TEST_CASE("pictures of every file icon" * doctest::skip()) {
    constexpr int kColumns = 1280 / 56;
    constexpr int kEach = kColumns * (800 / 56);
    std::vector<std::string> names;
    for (const auto& file : std::filesystem::directory_iterator(platform::resource_folder() / "file-icons")) {
        if (file.path().extension() == ".svg") names.push_back(file.path().stem().string());
    }
    std::ranges::sort(names);
    REQUIRE(names.size() > 600);
    for (std::size_t from = 0; from < names.size(); from += kEach) {
        const auto sheet = [&](bamboo::Ui&) {
            bamboo::Element root = bamboo::div().size_full().bg(look::tokens().frame);
            for (std::size_t i = from; i < std::min(from + kEach, names.size()); ++i) {
                const int place = static_cast<int>(i - from);
                bamboo::Element icon = bamboo::div().absolute().w(bamboo::px(48)).h(bamboo::px(48)).icon_svg(*look::file_icon_svg(names[i]));
                root.child(icon.left(static_cast<float>(place % kColumns * 56 + 4)).top(static_cast<float>(place / kColumns * 56 + 4)));
            }
            return root;
        };
        CHECK(test::save_picture(picture_folder() + "/file-icons-" + std::to_string(from / kEach + 1) + ".png", 1280, 800, sheet));
    }
}
