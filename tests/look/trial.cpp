#include "support/trial.hpp"

#include "look/widget_page.hpp"

#include <cstdlib>
#include <string_view>

int main() {
    guoi::test::WidgetPage page;
    return guoi::test::run_trial({.build = [&page](bamboo::Ui& ui) {
        // GUOI_LIGHT=1 opens it in light colours.
        if (const char* light = std::getenv("GUOI_LIGHT"); light && std::string_view(light) == "1") {
            guoi::look::choose(guoi::look::Shade::light, guoi::look::Accent::green);
        }
        return page.build(ui);
    }});
}
