// A view without a window that a test uses like a person does: it clicks on
// words, presses keys, types, waits, and asks what is on the screen.
//
//   test::Stage stage([&](bamboo::Ui& ui) { return page(ui); });
//   if (!stage.works()) return;           // no graphics driver on this computer
//   stage.click("Rename");
//   stage.type("basket.py");
//   stage.press(keys::kEnter);
//   CHECK(stage.shows("basket.py"));
//
// Add look::overlays(ui) in the view when menus, questions or Tab matter.
#pragma once

#include <bamboo/core/app.hpp>

#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace guoi::test {

class Stage {
public:
    explicit Stage(std::function<bamboo::Element(bamboo::Ui&)> view, int width = 900, int height = 600);
    ~Stage();
    Stage(const Stage&) = delete;
    Stage& operator=(const Stage&) = delete;

    [[nodiscard]] bool works() const;

    // Every one of these draws the view again until it is at rest. By words:
    // the text that says exactly this, or else the first that contains it.
    // False when it is not on the screen.
    bool click(std::string_view words);
    bool right_click(std::string_view words);
    bool hover(std::string_view words);
    void click(float x, float y);
    void right_click(float x, float y);
    bool middle_click(float x, float y); // false: nobody took it
    void hover(float x, float y);
    // Dragging: press on something and keep the button down, go to another
    // place, let go. In between the test may look at the screen and wait.
    bool pick_up(std::string_view words);
    bool carry_to(std::string_view words);
    void carry_to(float x, float y);
    void let_go();
    // For what follows the pointer while the button is down: code, a terminal,
    // the edge of a panel.
    void hold_pointer(float x, float y);
    void drag_pointer(float x, float y);
    void release_pointer();
    // 1 for each notch, above 0 away from the hand. False: nobody took it.
    bool wheel(float x, float y, float turned);
    // Ctrl, Shift and the like stay down until the next call.
    void hold_keys(int mods);
    // One key: keys::kEnter, 'A' ... It goes the way of a real one: first the
    // handlers of the whole window, then what has the keyboard.
    void press(int key, int mods = 0);
    // The key is still down, and the keyboard sends it again. Only the handlers
    // of the whole window are told that it is no new press.
    void press_again(int key, int mods = 0);
    void type(std::string_view text);
    // Lets time pass for platform::after(). No real waiting.
    void wait(float seconds);
    void resize(int width, int height);
    void draw();
    // Only when something asked for it, as a real window does. This finds a view
    // that changed and forgot to ask.
    void draw_when_asked();

    [[nodiscard]] bool shows(std::string_view words) const;
    // Every text on the screen, one per line. Good for the message of a CHECK.
    [[nodiscard]] std::string words() const;
    [[nodiscard]] bamboo::Rect place_of(std::string_view words) const;
    // The key of the field or the surface that has the keyboard; empty for none.
    [[nodiscard]] std::string keyboard() const;
    // How often the view was built, to test that it rests.
    [[nodiscard]] int builds() const;
    [[nodiscard]] std::string clipboard() const;
    bool save(const std::string& path);

private:
    struct State;
    std::unique_ptr<State> m_state;
};

} // namespace guoi::test
