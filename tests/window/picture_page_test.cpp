// Looking at a picture. Nothing is unpacked without a screen, so a file needs
// only the beginning of a picture here.
#include "whole_window.hpp"
#include "window/content.hpp"
#include "window/picture_size.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <string>

using namespace guoi;

namespace {

std::string number(int value) { return {static_cast<char>(value & 0xff), static_cast<char>(value >> 8)}; }

std::string gif(int width, int height, int frames) {
    std::string out = "GIF89a" + number(width) + number(height) + std::string(3, '\0');
    for (int i = 0; i < frames; ++i) {
        out += std::string("!\xf9\4\1\0\0\0\0", 8);
        out += "," + std::string(4, '\0') + number(width) + number(height) + std::string(1, '\0');
        out += std::string("\2\2D\1\0", 5);
    }
    return out + ";";
}

void open(test::WholeWindow& window, const std::string& name) {
    window.press('K', keys::kCtrl);
    window.type(name);
    window.press(keys::kEnter);
}

bamboo::Rect place_of_picture(std::string_view name) {
    const bamboo::Frame& frame = bamboo::detail::frame();
    for (std::size_t id = 0; id < frame.node_count(); ++id) {
        const bamboo::Node& node = frame.node(static_cast<bamboo::NodeId>(id));
        if (node.image_path.ends_with(name)) return node.rect;
    }
    return {};
}

} // namespace

TEST_CASE("the frames of a picture that moves are counted, also when the file is cut off") {
    const test::TemporaryFolder folder;
    const std::string moving = gif(100, 50, 7);
    const window::PictureSize size = window::picture_size(folder.write("a.gif", moving), moving);
    CHECK(size.width == 100);
    CHECK(size.height == 50);
    CHECK(size.pixels == 7u * 100 * 50);
    for (std::size_t length = 13; length < moving.size(); length += 5) {
        const std::string half = moving.substr(0, length);
        CHECK(window::picture_size(folder.write("half.gif", half), half).pixels <= 7u * 100 * 50);
    }
}

TEST_CASE("a picture that would fill the memory says so and is not unpacked") {
    const test::TemporaryFolder folder;
    CHECK(std::holds_alternative<window::PictureContent>(window::read_content(folder.write("a.gif", gif(1000, 1000, 60)))));
    const window::Content content = window::read_content(folder.write("b.gif", gif(1000, 1000, 70)));
    REQUIRE(std::holds_alternative<window::OtherContent>(content));
    CHECK(std::get<window::OtherContent>(content).kind == "Picture too big to show here");
}

TEST_CASE("a prepared picture cannot hide how many frames it has") {
    const test::TemporaryFolder folder;
    std::string frames;
    for (int i = 0; i < 70; ++i) frames += "," + std::string(4, '\0') + number(1000) + number(1000) + std::string("\0\2\1\x2c\0", 5);
    // The time of a frame with 5 bytes instead of 4: read as pieces, it swallows the first frames.
    const std::string bytes = "GIF89a" + number(1000) + number(1000) + std::string(3, '\0') + std::string("!\xf9\5\0\0\0\0\0", 8) + frames + ";";
    CHECK(window::picture_size(folder.write("a.gif", bytes), bytes).pixels == 70'000'000u);
    CHECK(std::holds_alternative<window::OtherContent>(window::read_content(folder.write("b.gif", bytes))));
}

TEST_CASE("a picture is shown whole and grows around its middle") {
    test::WholeWindow window({});
    if (!window.works()) return;
    window.write("loaf.gif", gif(2000, 1000, 1));
    window.start_again();
    open(window, "loaf.gif");
    CHECK(window.shows("2000 × 1000"));
    const bamboo::Rect whole = place_of_picture("loaf.gif");
    CHECK(whole.w > 900);
    CHECK(whole.x > 240);
    CHECK(whole.x + whole.w < 1280);

    for (int i = 0; i < 4; ++i) window.press('=', keys::kCtrl);
    const bamboo::Rect close = place_of_picture("loaf.gif");
    CHECK(close.w == doctest::Approx(whole.w * std::pow(1.25, 4)).epsilon(0.01));
    CHECK(close.x + close.w / 2 == doctest::Approx(whole.x + whole.w / 2).epsilon(0.005));
    CHECK(close.y + close.h / 2 == doctest::Approx(whole.y + whole.h / 2).epsilon(0.005));

    window.press('0', keys::kCtrl);
    CHECK(place_of_picture("loaf.gif").w == doctest::Approx(whole.w));
}

TEST_CASE("a picture that changes on disk is shown anew under another spelling of its path") {
    test::WholeWindow window({});
    if (!window.works()) return;
    window.write("plot.gif", gif(300, 200, 1));
    window.start_again();
    open(window, "plot.gif");
    CHECK(place_of_picture("bakery/plot.gif").w == doctest::Approx(300));
    window.write("plot.gif", gif(400, 200, 2));
    window.window().focus_changed(true);
    window.settle();
    CHECK(window.shows("400 × 200"));
    CHECK(place_of_picture("bakery/./plot.gif").w == doctest::Approx(400));
}

TEST_CASE("a page has its whole height, also beside more files than fit in the window") {
    test::WholeWindow::Files files;
    for (int i = 100; i < 160; ++i) files.emplace_back("note-" + std::to_string(i) + ".md", "# Note\n");
    test::WholeWindow window(files);
    if (!window.works()) return;
    window.write("loaf.gif", gif(300, 200, 1));
    window.write("recipes.zip", std::string("PK\3\4\0\0", 6));
    window.start_again();
    open(window, "loaf.gif");
    const bamboo::Rect picture = place_of_picture("loaf.gif");
    CHECK(picture.w == doctest::Approx(300)); // it fits, so nobody makes it smaller
    CHECK(picture.y > 250);

    open(window, "recipes.zip");
    CHECK_MESSAGE(window.stage().place_of("Archive, ").y > 350, window.stage().words());
}
