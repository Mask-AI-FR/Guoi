// The Run button: what it starts, and the question before the very first time.
// Nothing out of a project runs before somebody has seen the command.
#pragma once

#include "look/widgets.hpp"
#include "window/lifetime.hpp"
#include "window/run_guess.hpp"
#include "window/workspace.hpp"

#include <functional>
#include <string>
#include <vector>

namespace guoi::window {

class Runner {
public:
    // The workspace may be another one at each call.
    explicit Runner(std::function<Workspace&()> workspace) : m_workspace(std::move(workspace)) {}

    void start();
    void stop();
    [[nodiscard]] bool running() const;
    // Every command that would make sense here, and one's own. The menu ends at `right`.
    void open_menu(float right, float y);
    [[nodiscard]] std::string tip() const; // what a press on the button does now
    void ended(int code);

private:
    using Guesses = std::vector<RunGuess>;
    void guess(const std::function<void(const Guesses&)>& then);
    void start_chosen();
    void start_open_file();
    void ask(const Guesses& guesses);
    void choose(RunChoice choice);
    void launch(const std::string& command);
    void show_menu(float right, float y, const Guesses& guesses);

    std::function<Workspace&()> m_workspace;
    Lifetime m_lifetime;
};

} // namespace guoi::window
