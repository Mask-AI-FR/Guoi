// The terminals at the bottom of the window.
#pragma once

#include "keys/keys.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace guoi::terminal {

class Terminals {
public:
    struct Hooks {
        std::function<void()> hide;        // the user closed the panel
        std::function<void(int code)> ran; // a run() command ended by itself
        // Ctrl+click on the name of a file that a program wrote. Lines and
        // columns begin at 1; 0 = none was written. Empty: files are no links.
        std::function<void(const std::string& path, int line, int column)> open = {};
    };
    Terminals(std::string folder, Hooks hooks);
    ~Terminals(); // ends every program in them
    Terminals(const Terminals&) = delete;
    Terminals& operator=(const Terminals&) = delete;

    // The row of tabs and the chosen terminal. Opens a first one when there is none.
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui);
    void set_font_size(float size);
    void focus();
    [[nodiscard]] bool focused() const;
    // A program such as vim or htop fills the chosen terminal: keys are for it.
    [[nodiscard]] bool filled() const;
    void add(const std::string& folder = {});
    // Runs a command in a tab of its own and shows its output. Using the same
    // title again replaces the run before it, once that one has really ended:
    // it may still hold a port or a file.
    void run(const std::string& title, const std::string& command);
    void stop(const std::string& title);
    [[nodiscard]] bool running(const std::string& title) const;
    // Titles of tabs in which a program is still working.
    [[nodiscard]] std::vector<std::string> busy() const;
    // What can be done with the tabs, for the list of all commands. Only
    // useful while the panel is on the screen.
    [[nodiscard]] std::vector<keys::Command> commands() const;

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::terminal
