#include "support/trial.hpp"

#include "look/widgets.hpp"
#include "terminal/terminals.hpp"

#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

using namespace guoi;

namespace {

std::string setting(const char* name, const std::string& otherwise) {
    const char* value = std::getenv(name);
    return value && *value ? value : otherwise;
}

} // namespace

// The terminals alone, below an empty page. F5 runs GUOI_COMMAND, Shift+F5
// stops it; GUOI_FOLDER is the project; GUOI_LIGHT=1 opens it in light colours.
int main() {
    const std::string command = setting("GUOI_COMMAND", "for i in 1 2 3; do echo line $i; sleep 0.3; done");
    bool shown = true;
    bool first = true;
    float size = 12.5f;
    auto terminals = std::make_unique<terminal::Terminals>(
        setting("GUOI_FOLDER", std::filesystem::current_path()),
        terminal::Terminals::Hooks{[&shown] { shown = false; }, [](int code) { look::say("It ended with " + std::to_string(code)); },
                                   [](const std::string& path, int line, int column) {
                                       look::say("Opens " + path + " at " + std::to_string(line) + ":" + std::to_string(column));
                                   }});
    const auto toggle = [&] {
        shown = !shown;
        if (shown) terminals->focus();
    };
    const auto zoom = [&](float by) { terminals->set_font_size(size += by); };
    const auto everywhere = keys::Focus::everywhere;
    const int result = test::run_trial({
        .build = [&](bamboo::Ui& ui) {
            if (std::exchange(first, false)) {
                if (std::getenv("GUOI_LIGHT")) look::choose(look::Shade::light, look::Accent::green);
                terminals->focus();
            }
            bamboo::Element page = bamboo::div().flex_col().size_full().bg(look::tokens().slab);
            page.child(bamboo::div().grow(1).shrink(1).min_h(bamboo::px(60)));
            if (shown) page.child(bamboo::div().flex_col().h(bamboo::pct(75)).child(terminals->build(ui)));
            return page;
        },
        .commands = [&] {
            std::vector<keys::Command> out = terminals->commands();
            out.push_back({"terminal.new", "New terminal", keys::chords({"Ctrl+Shift+J"}), [&] { terminals->add(); }, {}, everywhere});
            out.push_back({"panel", "Terminal", keys::chords({"Ctrl+J"}), toggle, {}, everywhere});
            out.push_back({"run", "Run", keys::chords({"F5"}), [&] { terminals->run("Run", command); }, {}, everywhere});
            out.push_back({"stop", "Stop", keys::chords({"Shift+F5"}), [&] { terminals->stop("Run"); }, {}, everywhere});
            out.push_back({"bigger", "Bigger", keys::chords({"F8"}), [&] { zoom(2); }, {}, everywhere});
            out.push_back({"smaller", "Smaller", keys::chords({"F7"}), [&] { zoom(-2); }, {}, everywhere});
            return out;
        },
        .holder = [&] { return terminals->focused() ? keys::Holder::terminal : keys::Holder::code; },
    });
    terminals.reset(); // its programs end before the window's threads do
    return result;
}
