// The terminals at the bottom of the window.
#pragma once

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
        std::function<void(int code)> ran; // a run() command ended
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
    void add(const std::string& folder = {});
    // Runs a command in a tab of its own and shows its output. Using the same
    // title again replaces the run before it.
    void run(const std::string& title, const std::string& command);
    void stop(const std::string& title);
    [[nodiscard]] bool running(const std::string& title) const;
    // Titles of tabs in which a program is still working.
    [[nodiscard]] std::vector<std::string> busy() const;

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::terminal
