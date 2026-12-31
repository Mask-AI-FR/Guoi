#include "window/window.hpp"

#include "look/widgets.hpp"
#include "lsp/farewell.hpp"
#include "platform/tasks.hpp"
#include "platform/unfinished.hpp"
#include "settings/settings.hpp"
#include "window/beginning.hpp"
#include "window/main_window.hpp"
#include "window/view_actions.hpp"

#include <bamboo/core/post.hpp>
#include <bamboo/core/window_extras.hpp>

#include <chrono>
#include <future>
#include <memory>
#include <utility>

namespace guoi::window {

namespace {

// Usually the answer is there before the window is. On a disk that sleeps or a
// network drive that hangs, the window comes first and the tabs later.
constexpr auto kLongestWait = std::chrono::milliseconds(200);

void connect_tasks(bamboo::Ui& ui) {
    platform::set_window_hooks({[] { bamboo::post([] { platform::run_window_tasks(); }); },
                                [&ui] { ui.request_repaint(); },
                                [&ui](float seconds, std::function<void()> task) { ui.schedule_after(seconds, std::move(task)); }});
}

// The window, and what it will show first while that is still being read.
class Opening {
public:
    explicit Opening(const Start& start) {
        const auto promise = std::make_shared<std::promise<Beginning>>();
        m_beginning = promise->get_future();
        platform::in_background([promise, start, before = settings::remembered().folders] { promise->set_value(find_beginning(start, before)); },
                                [this] { begin(); });
    }

    [[nodiscard]] MainWindow* window() { return m_window.get(); }
    // The window's own things go while there still is a Ui they can speak to.
    void end() {
        m_window.reset();
        platform::set_window_hooks({});
    }
    [[nodiscard]] MainWindow& window_for(bamboo::Ui& ui) {
        if (m_window) return *m_window;
        connect_tasks(ui);
        m_window = std::make_unique<MainWindow>(ui);
        m_window->check_for_updates_on_start();
        if (settings::remembered().maximized) ui.window_maximize();
        if (m_beginning.wait_for(kLongestWait) == std::future_status::ready) begin();
        return *m_window;
    }

private:
    void begin() {
        if (m_window && m_beginning.valid()) m_window->begin(m_beginning.get());
    }

    std::future<Beginning> m_beginning;
    std::unique_ptr<MainWindow> m_window;
};

} // namespace

int run(const Start& start) {
    settings::load();
    settings::learn_program_folders();
    look::load_fonts();
    use_chosen_colours();
    Opening opening(start);
    bamboo::WindowOptions options;
    options.title = "Guoi";
    options.width = settings::remembered().width;
    options.height = settings::remembered().height;
    options.size_limits = {.min_width = 480, .min_height = 320};
    options.vsync = true;
    options.native_titlebar = false;
    options.on_close_request = [&opening] { return !opening.window() || opening.window()->may_close(); };
    options.on_files_dropped = [&opening](const std::vector<std::string>& paths) {
        if (opening.window()) opening.window()->dropped(paths);
    };
    options.on_focus_change = [&opening](bool focused) {
        if (opening.window()) opening.window()->focus_changed(focused);
    };
    bamboo::before_window_ends([&opening] { opening.end(); });
    const int result = bamboo::App::run(options, [&opening](bamboo::Ui& ui) { return opening.window_for(ui).build(); });
    settings::finish();
    platform::wait_for_the_unfinished();
    lsp::wait_for_farewells();
    return result;
}

} // namespace guoi::window
