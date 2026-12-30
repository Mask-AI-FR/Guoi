// Pictures of the window to look at, at two sizes, dark and light:
//   GUOI_PICTURES=/some/folder guoi_window_tests -tc="pictures*" --no-skip
#include "whole_window.hpp"

#include <doctest/doctest.h>

#include <cstdlib>

using namespace guoi;

namespace {

const test::WholeWindow::Files kFiles = {
    {"api/main.go", "package main\n\nfunc main() {\n\tprintln(\"open\")\n}\n"},
    {"shop/orders.py", "from dataclasses import dataclass\n\n\n@dataclass\nclass Item:\n    name: str\n    price: int  # in cents\n\n\ndef total(order: list[Item]) -> int:\n    return sum(item.price for item in order)\n"},
    {"shop/prices.py", "FLOUR = 120\nBUTTER = 340\n"},
    {"web/index.html", "<h1>Bakery</h1>\n"},
    {"README.md", "# Bakery\n\nA small shop.\n"},
    {"package.json", "{\"scripts\": {\"dev\": \"vite\"}}\n"}};

void open(test::WholeWindow& window, std::string_view typed) {
    window.press('K', keys::kCtrl);
    window.type(typed);
    window.press(keys::kEnter);
}

struct Screen {
    std::string name;
    int width;
    int height;
    settings::Theme theme;
};

void all(const std::string& folder, const Screen& screen) {
    test::WholeWindow window(kFiles, screen.width, screen.height);
    if (!window.works()) return;
    settings::change([&screen](settings::Settings& now) { now.theme = screen.theme; });
    const auto save = [&](const char* what) { CHECK(window.stage().save(folder + "/" + screen.name + "-" + what + ".png")); };
    window.settle();
    save("empty");
    open(window, "prices");
    open(window, "README");
    open(window, "orders");
    window.press('J', keys::kCtrl);
    window.press('1', keys::kCtrl);
    window.type("x");
    save("code");
    window.press('K', keys::kCtrl);
    window.type("or");
    save("find");
    window.press(keys::kEscape);
    window.press(keys::kF1 + 4);
    save("run");
    window.press(keys::kEscape);
    window.press('O', keys::kCtrl);
    save("open");
    window.press(keys::kEscape);
    window.press('W', keys::kCtrl);
    save("close");
    window.click("Do not save");
    window.press(',', keys::kCtrl);
    save("settings");
}

} // namespace

TEST_CASE("pictures of the window" * doctest::skip()) {
    const char* folder = std::getenv("GUOI_PICTURES");
    if (!folder) return;
    all(folder, {"dark", 1280, 800, settings::Theme::dark});
    all(folder, {"light", 1280, 800, settings::Theme::light});
    all(folder, {"small", 900, 600, settings::Theme::dark});
    all(folder, {"tiny", 480, 320, settings::Theme::light});
}
