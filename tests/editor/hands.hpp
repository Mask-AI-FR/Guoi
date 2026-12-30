// A person at the editor, without a window: types, presses keys and uses the
// mouse on a view that is really built, with a clipboard and with scrolling.
//
// Texts carry their cursors: "one ¦two" has the caret before "two", and in
// "one «two¦" the word is selected from left to right ("¦two»": the other way).
#pragma once

#include "editor/view.hpp"

#include <bamboo/core/app.hpp>
#include <bamboo/core/frame.hpp>
#include <bamboo/component/registry.hpp>
#include <bamboo/ui/theme.hpp>

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::test {

// The parts of a window that the editor asks for.
class HeadlessUi : public bamboo::Ui {
public:
    bamboo::Theme& theme() override { return m_theme; }
    bamboo::ComponentRegistry& components() override { return m_components; }
    float scale() const override { return 1; }
    float width() const override { return 800; }
    float height() const override { return 420; }
    int held_modifiers() const override { return held; }
    void request_repaint() override { asked = true; }
    void show_overlay(std::string, const bamboo::Props&, float, float) override {}
    void hide_overlay() override {}
    void request_focus(std::string key) override { focus = std::move(key); }
    bool surface_focused(std::string_view key) const override { return focus == key; }
    bamboo::PointerPosition pointer_position() const override { return pointer; }
    bamboo::Element find(std::string_view key) override;
    void set_clipboard_text(const std::string& text) override { clipboard = text; }
    std::string get_clipboard_text() const override { return clipboard; }
    bamboo::ime::ImeService* ime() override { return input_method; }
    const bamboo::ime::ImeService* ime() const override { return input_method; }
    float scroll_offset(std::string_view key) override { return scroll[std::string(key)]; }
    void set_scroll_offset(std::string_view key, float y) override { scroll[std::string(key)] = y; }

    std::string focus;
    std::string clipboard;
    bamboo::PointerPosition pointer;
    std::map<std::string, float> scroll;
    int held = 0;
    bool asked = false; // for a new drawing
    bamboo::ime::ImeService* input_method = nullptr;

private:
    bamboo::Theme m_theme = bamboo::Theme::dark();
    bamboo::ComponentRegistry m_components;
};

class Hands {
public:
    // The ending of `file` picks the language: .py, .go, .js, .html, else none.
    explicit Hands(std::string_view marked, const std::string& file = "code.py", const editor::Options& options = {});
    Hands(std::string_view marked, const syntax::Language& language, const editor::Options& options);
    // A text without marks, such as a very big one.
    Hands(const text::Text& text, const syntax::Language& language, const editor::Options& options);
    ~Hands();
    Hands(const Hands&) = delete;
    Hands& operator=(const Hands&) = delete;

    // The text as it is now, with its cursors.
    [[nodiscard]] std::string shows() const;
    [[nodiscard]] std::string text() const { return document.text().str(); }

    void type(std::string_view signs);
    void press(int key, int mods = 0);
    void press(int key, int mods, int times);
    void run(std::string_view command); // "undo" for "editor.undo"

    // The mouse, on the row and the letter of what is on screen.
    struct At {
        int row = 0;
        int cell = 0;
    };
    void click(At at, int mods = 0, int times = 1);
    void hold(At at, int mods = 0);
    void drag(At at);
    void let_go();
    void click_pixel(float x, float y, int mods = 0);
    void right_click(At at);
    void middle_click(At at);
    bool wheel(float dx, float dy, int mods = 0); // true when the editor took it
    void glide(float distance); // the text moves up on the screen, before it is built again
    void scroll_to(float top);  // with the scroll bar
    void rest(At at);      // moves the pointer there without pressing
    void leave_code();
    // The pointer lies there now, but nobody moved it: the window came to it.
    void find_pointer(At at);
    // Runs what waits for a moment to pass, whatever time it asked for.
    void wait();
    void resize(float width, float height); // a panel opens, the window gets narrower
    void shift(float left); // a side bar opens and moves the code to the right
    void hide(); // another file is shown in its place

    // Builds the view again, as the window does after each of the above.
    void build();
    // The window builds only when somebody asks. True when the picture became
    // another one without that: a person would not see it before the next key.
    [[nodiscard]] bool changed_silently() const { return m_silently; }
    [[nodiscard]] float scrolled() { return ui.scroll_offset("test/scroll"); }
    [[nodiscard]] float scroll_end() const; // as far as the wheel goes
    [[nodiscard]] std::pair<float, float> pixel(At at);
    // Everything written on the screen, row after row, and the boxes behind it.
    [[nodiscard]] std::vector<std::string> written() const;

    // The box with this key in the window, such as something inside a card.
    [[nodiscard]] bool on_screen(std::string_view key) const;
    // Where the card is that has the box with this key in it, in the code area.
    [[nodiscard]] std::optional<bamboo::Rect> card_with(std::string_view key) const;
    // Where the caret is drawn, in the code area. Nothing when it is out of sight.
    [[nodiscard]] std::optional<bamboo::Rect> caret_box();
    [[nodiscard]] const bamboo::Rect& area() const { return m_area; }
    // The element that has the keyboard, with what the window calls on it.
    [[nodiscard]] bamboo::Node& code() { return node("test/code"); }

    HeadlessUi ui;
    editor::Document document;
    syntax::Syntax syntax;
    editor::View view;

private:
    [[nodiscard]] bamboo::Node& node(std::string_view key);
    void lay_out(bamboo::Rect area);
    void stop_at_the_end();
    void tell_pointer(); // the code hears where the pointer is

    bamboo::Frame m_frame;
    bamboo::Rect m_area; // the place of the code in the window
    std::uint32_t m_generation = 0;
    bool m_placed = false;
    std::size_t m_picture = 0; // all that could be seen after the last build
    bool m_silently = false;
    std::vector<std::function<void()>> m_waiting;
};

} // namespace guoi::test
