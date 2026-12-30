// What one view is made of, and the few things all its parts need: the owner is
// told what happened, everything follows the text, and callbacks of the window
// do nothing once the view is gone. Only files of this folder include it.
#pragma once

#include "editor/cards.hpp"
#include "editor/document.hpp"
#include "editor/find_commands.hpp"
#include "editor/finding.hpp"
#include "editor/layout.hpp"
#include "editor/marks.hpp"
#include "editor/pairs.hpp"
#include "editor/pointer.hpp"
#include "editor/resting.hpp"
#include "editor/screen.hpp"
#include "editor/snippet_run.hpp"
#include "editor/typing_run.hpp"
#include "editor/view.hpp"

#include <functional>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace guoi::editor {

struct Pane : std::enable_shared_from_this<Pane> {
    Pane(View& view, const std::string& name, Document& text, syntax::Syntax& colours);
    ~Pane();
    Pane(const Pane&) = delete;
    Pane& operator=(const Pane&) = delete;

    View& owner; // for the hooks its owner has set
    const std::string key;       // the code: what has the keyboard
    const std::string frame_key; // the code and what floats over it
    Document& document;
    syntax::Syntax& syntax;
    Options options;
    Layout layout;
    Screen screen;
    TypingRun run;
    Closers closers;
    SnippetRun snippet;
    PointerState pointer;
    Resting resting;
    Marks marks;
    Cards cards;
    Finding finding;
    FindBar find_bar;
    std::vector<std::vector<Cursor>> grown; // what was selected before each "bigger"
    bamboo::Ui* ui = nullptr; // set at the first build; the window outlives every view
    bool wants_focus = false; // at the next build
    // The code gets the keyboard, with everything that is typed from now on.
    void take_keyboard();

    // Runs something the user did. Afterwards the caret is in the window, what
    // hides it is unfolded, and the owner knows that something moved.
    void act(const std::function<void()>& action, Screen::Reveal reveal = Screen::Reveal::nearest);
    // One change as if typed; belongs to the undo step before when `kind` goes on.
    void change(std::vector<text::Edit> edits, std::vector<Cursor> after, TypingRun::Kind kind = TypingRun::Kind::none);
    // Runs something that moves the rows but not the text, such as bigger letters
    // or everything folded. The line with the caret stays where it is; when it is
    // not in the window, the line at the top does.
    void keep_place(const std::function<void()>& action);

    [[nodiscard]] const text::Text& text() const { return document.text(); }
    [[nodiscard]] const Cursor& main_cursor() const { return document.cursors().back(); }
    [[nodiscard]] text::Position caret() const { return text().position(main_cursor().head); }
    [[nodiscard]] bool focused() const;
    [[nodiscard]] int held_keys() const { return ui ? ui->held_modifiers() : 0; }
    // Seconds since some start; only differences mean something.
    [[nodiscard]] static double now();

    // A callback for the window that does nothing once this view is gone.
    template <class Task>
    [[nodiscard]] auto callback(Task task) {
        return [weak = weak_from_this(), task = std::move(task)](auto... values) {
            using Result = std::invoke_result_t<const Task&, Pane&, decltype(values)...>;
            const std::shared_ptr<Pane> pane = weak.lock();
            if constexpr (std::is_void_v<Result>) {
                if (pane) task(*pane, std::move(values)...);
            } else {
                return pane ? task(*pane, std::move(values)...) : Result{};
            }
        };
    }

private:
    void follow(const text::Text& now, const std::vector<text::Change>& changes);

    int m_listener = 0;
    int m_acting = 0;
};

} // namespace guoi::editor
