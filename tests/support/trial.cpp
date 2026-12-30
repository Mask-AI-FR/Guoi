#include "support/trial.hpp"

#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <bamboo/core/post.hpp>

#include <cstdio>
#include <cstdlib>

namespace guoi::test {

namespace {

void connect(bamboo::Ui& ui, const Trial& trial) {
    platform::set_window_hooks({[] { bamboo::post([] { platform::run_window_tasks(); }); },
                                [&ui] { ui.request_repaint(); },
                                [&ui](float seconds, std::function<void()> task) { ui.schedule_after(seconds, std::move(task)); }});
    ui.add_global_key_handler([&trial](const bamboo::GlobalKeyEvent& event) {
        if (!trial.commands || look::overlay_open()) return bamboo::KeyResult{};
        const std::vector<keys::Command> commands = trial.commands();
        const keys::Command* command = keys::find(commands, event, trial.holder ? trial.holder() : keys::Holder::code);
        if (!command) return bamboo::KeyResult{};
        command->run();
        return bamboo::KeyResult{.handled = true, .suppress_text = true};
    });
}

// A hidden screen says here how big it is. A bigger window would be cut off.
void fit_screen(bamboo::WindowOptions& options) {
    const char* size = std::getenv("GUOI_SCREEN");
    int width = 0, height = 0;
    if (!size || std::sscanf(size, "%dx%d", &width, &height) != 2 || width < 200 || height < 200) return;
    options.width = width;
    options.height = height;
}

} // namespace

int run_trial(Trial trial) {
    look::load_fonts();
    look::choose(look::Shade::dark, look::Accent::green);
    bamboo::WindowOptions options;
    options.title = "Guoi trial";
    options.width = 1280;
    options.height = 800;
    fit_screen(options);
    options.native_titlebar = false;
    bool connected = false;
    return bamboo::App::run(options, [&](bamboo::Ui& ui) {
        if (!connected) connect(ui, trial);
        connected = true;
        bamboo::Element root = bamboo::div().flex_col().size_full().bg(look::tokens().frame);
        root.child(trial.build(ui));
        root.child(look::overlays(ui));
        return root;
    });
}

} // namespace guoi::test
