// The tabs of the terminals: opening, closing, running again, and the news
// that come from their programs. Only files of this folder include it.
#pragma once

#include "look/tokens.hpp"
#include "terminal/pane.hpp"
#include "terminal/tab_row.hpp"
#include "terminal/terminals.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace guoi::terminal {

struct Tab {
    int id = 0;
    std::shared_ptr<Pane> pane;
    std::string run = {};     // the title it was run with; empty for the user's shell
    std::string command = {}; // of a run, the newest one
    bool again = false;       // that one starts as soon as the one before is gone
    std::string given = {};   // the name that the user gave it
    std::string name = {};    // the name it has by itself, as last seen
    bool rang = false;

    [[nodiscard]] bool works() const; // a program would be stopped by closing it
};

struct Terminals::State : std::enable_shared_from_this<Terminals::State> {
    State(std::string place, Hooks with) : folder(std::move(place)), hooks(std::move(with)) {}

    const std::string folder;
    const Hooks hooks;
    std::vector<Tab> tabs;
    std::vector<Tab> leaving; // closed, but their programs have not ended yet
    int chosen = 0;
    std::shared_ptr<TabRow> row;
    bamboo::Ui* ui = nullptr;
    bamboo::Rect area{}; // where the terminals are in the window
    float font_size = 12.5f;
    bool wants_focus = false;

    void open(const std::string& place);
    void run(const std::string& title, const std::string& command);
    void stop(const std::string& title);
    void choose(int id);
    void take_keyboard(); // in the next picture, for the terminal that is chosen then
    void step(int by);
    void close(const std::vector<int>& ids); // asks first when something works there
    void close_others(int id);
    void rename(int id, const std::string& name);
    void begin_rename(int id);
    void end_everything();
    // Before each picture: it shows what is new until now.
    void begin_picture();

    [[nodiscard]] Tab* tab(int id);
    [[nodiscard]] Tab* run_named(const std::string& title);
    [[nodiscard]] bool has_keyboard() const;
    [[nodiscard]] std::vector<std::string> names() const;
    [[nodiscard]] std::vector<TabView> views() const;

    template <class Task>
    [[nodiscard]] auto callback(Task task) {
        return while_alive(weak_from_this(), std::move(task));
    }

private:
    std::optional<look::Shade> m_shade;
    int m_last_number = 0;
    bool m_drawn = false; // since the last time that a new picture was asked for
    double m_asked_picture = 0;
    bool m_names_asked = false;

    [[nodiscard]] std::shared_ptr<Pane> make_pane(const std::string& place, const std::string& command);
    void add(Tab tab);
    void renew(Tab& tab);
    void close_now(int id);
    void take_names();

    // News from the terminal with this number.
    void changed(int number);
    void rang(int number);
    void ended(int number);
    void gone(int number);
    [[nodiscard]] Tab* showing(int number);
};

} // namespace guoi::terminal
