#include "support/screen.hpp"

namespace guoi::test {

bamboo::Embedded* hidden_screen(std::function<bamboo::Element(bamboo::Ui&)> build) {
    static std::function<bamboo::Element(bamboo::Ui&)> current;
    current = std::move(build);
    static bamboo::Embedded* const screen =
        bamboo::Embedded::offscreen(bamboo::Theme::current(), [](bamboo::Ui& ui) { return current(ui); }).release();
    return screen;
}

} // namespace guoi::test
