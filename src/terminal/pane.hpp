// What one terminal on the screen is made of. Only files of this folder include it.
#pragma once

#include "terminal/links.hpp"
#include "terminal/selection.hpp"
#include "terminal/session.hpp"
#include "terminal/while_alive.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace guoi::terminal {

struct Sizes {
    float font = 12.5f;
    float row = 20;
    float cell = 7.5f;
    float lift = 2;  // from the top of a row to its letters
    float pixel = 1; // one dot of the screen
};

// Between the edges of the panel and the words.
inline constexpr float kSpaceLeft = 18;
inline constexpr float kSpaceRight = 14; // the scroll bar lies here
inline constexpr float kSpaceAbove = 4;
inline constexpr float kSpaceBelow = 8;

struct PointerState {
    enum class Drag { none, select, bar, program };
    Drag drag = Drag::none;
    float x = 0;
    float y = 0;
    float grab = 0;   // where on the thumb of the bar it was pressed
    int clicks = 0;
    double click_time = 0;
    float click_x = 0;
    float click_y = 0;
    int turn = 0;     // stops the timer of an older drag
    float wheel = 0;  // parts of a row that a soft wheel has turned so far
};

// The link under the pointer while Ctrl is held.
struct LinkState {
    std::optional<PlacedLink> found;
    std::string path; // of a file that is there
    int turn = 0;     // answers from the disk to an older question are dropped
    [[nodiscard]] bool works() const { return found && (!found->link.address.empty() || !path.empty()); }
};

struct Pane : std::enable_shared_from_this<Pane> {
    struct Hooks {
        std::function<void(const std::string& path, int line, int column)> open; // empty: files are no links
        std::function<void()> changed; // there may be something new to show
        std::function<void()> bell;
        std::function<void()> ended;
        std::function<void()> gone;
    };
    // `command` is empty for the user's shell.
    Pane(int number, std::string folder, std::string command, Hooks hooks);

    const int number;          // no other one has it, or had it before
    const std::string key;     // who has the keyboard
    const std::string folder;  // where it started
    const std::string command;
    Hooks hooks;
    std::unique_ptr<Session> session; // nothing until it is known how much fits
    Selection selection;
    std::optional<std::int64_t> top; // the first row on the screen after scrolling back; nothing: the end
    PointerState pointer;
    LinkState link;
    Sizes sizes;
    bamboo::Rect area{};
    bamboo::Ui* ui = nullptr; // set at the first build; the window outlives every terminal
    bool wants_focus = false;
    bool has_focus = false;   // as the program knows it
    Size asked_size{};        // the program has it, or gets it in a moment

    void measure(bamboo::Ui& in, float font_size);
    // The place of the terminal in the window. The first one starts the program.
    void set_area(bamboo::Rect now);
    void start(Size size);
    void take_size(Size size);
    void restyle(); // the colours have changed
    void scroll_to(std::int64_t row);
    void scroll_by(std::int64_t rows);
    void to_the_end();

    [[nodiscard]] Size size_that_fits() const;
    [[nodiscard]] std::int64_t first_shown(const Screen& screen) const;
    [[nodiscard]] float x_of(int cell) const; // on a dot of the screen
    [[nodiscard]] float y_of(std::int64_t row, std::int64_t first) const;
    [[nodiscard]] bool running() const { return session && session->running(); }
    [[nodiscard]] int held_keys() const { return ui ? ui->held_modifiers() : 0; }

    template <class Task>
    [[nodiscard]] auto callback(Task task) {
        return while_alive(weak_from_this(), std::move(task));
    }
};

// Seconds since some start; only differences mean something.
[[nodiscard]] double seconds_now();

} // namespace guoi::terminal
