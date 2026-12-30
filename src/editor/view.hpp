// The code on screen: draws a Document and turns keys and the mouse into edits.
#pragma once

#include "editor/document.hpp"
#include "keys/keys.hpp"
#include "syntax/syntax.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::editor {

// Something worth underlining, such as an error from a language server.
struct Mark {
    enum class Level : std::uint8_t { error, warning, info, hint };
    text::Range range;
    Level level = Level::error;
    std::string message;
    std::string source; // "gopls"
    std::string code;   // "unusedvar"
};

// Something that floats next to a place in the text: suggestions, help.
struct Card {
    text::Position at;
    // Below its line stands what one works with, such as a list; above it what
    // only explains and makes room for the first. Each goes to the other side
    // when it has no room.
    bool above = false;
    float width = 0;    // used to keep it inside the window
    float height = 0;
    std::function<bamboo::Element(bamboo::Ui&)> build;
    float shift = 0; // to the right of its place; below 0: words with space before them stand under the code
};

struct Options {
    float font_size = 13;
    int tab_size = 4;
    bool tabs = false; // the Tab key puts a tab instead of spaces
    bool close_brackets = true;
    bool wrap = false; // long lines go on below instead of to the right
};

class View {
public:
    // `key` is unique in the window. Document and Syntax must live longer.
    View(std::string key, Document& document, syntax::Syntax& syntax);
    ~View();
    View(const View&) = delete;
    View& operator=(const View&) = delete;

    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui);
    void focus();
    [[nodiscard]] bool focused() const;
    void set_options(const Options& options);
    [[nodiscard]] const syntax::Syntax& syntax() const;

    [[nodiscard]] text::Position caret() const;
    [[nodiscard]] text::Range selection() const; // of the last cursor
    [[nodiscard]] std::string selected_text() const;
    // Moves the caret and brings it into view, unfolding what hides it.
    void select(text::Range range);
    // The line at the top of the window, to come back to the same view later.
    [[nodiscard]] int first_line() const;
    void scroll_to_line(int line);

    // As if typed, at every cursor. One undo step.
    void insert(std::string_view text);
    // Puts a suggestion in place of `replaced` at the last cursor, and in place
    // of the same text around every other cursor. In a snippet, $1, $2 and
    // ${1:words} are places the Tab key visits, $0 is the last one; \$, \} and
    // \\ are the signs themselves, a tab is one step of indent, and lines after
    // the first start like the line it goes into. `also` holds other edits of
    // the same undo step, such as an import; all ranges speak about the text as
    // it is before this call.
    void insert_snippet(text::Range replaced, std::string_view snippet,
                        const std::vector<std::pair<text::Range, std::string>>& also = {});
    // Several edits at once, as one undo step. Keeps the caret where it is.
    void apply(const std::vector<std::pair<text::Range, std::string>>& edits);

    void set_marks(std::vector<Mark> marks);
    [[nodiscard]] const std::vector<Mark>& marks() const;
    void show_card(std::string_view id, Card card);
    void hide_card(std::string_view id);
    [[nodiscard]] bool card_shown(std::string_view id) const;

    // Everything the editor can do, for menus, shortcuts and "find a command".
    // Copy, paste and undo are in it too: the view itself only handles keys that
    // are no commands (typing, arrows, Enter, Backspace, Delete, Tab, Escape).
    [[nodiscard]] std::vector<keys::Command> commands();

    // Set by whoever owns the view. All run on the window thread.
    std::function<bool(int key, int mods)> before_key;    // true = the key is taken
    std::function<void(std::string_view typed)> on_typed; // after the text changed
    std::function<void()> on_moved;                       // the caret or selection changed
    std::function<void(text::Position)> on_rest;          // the pointer rests on code
    std::function<void()> on_leave;                       // the pointer moved away
    std::function<void(text::Position)> on_follow;        // Ctrl+click
    std::function<void(float x, float y)> on_menu;        // right click, in the window
    std::function<void(int steps)> on_zoom;               // Ctrl+wheel: 1 = bigger, -1 = smaller

private:
    struct State;
    std::unique_ptr<State> m_state;
};

} // namespace guoi::editor
