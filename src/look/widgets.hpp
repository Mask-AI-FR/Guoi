// The parts every screen is made of. Same shapes, same keys, everywhere.
//
// All of them work with the keyboard: Tab and Shift+Tab go from one to the
// next, Enter and Space press, arrows move inside a choice or a menu. A click
// on a button leaves the keyboard where it was, so nobody loses the text they
// were writing in.
#pragma once

#include "look/icons.hpp"

#include <bamboo/components/text/TextTypes.hpp>
#include <bamboo/core/app.hpp>

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::look {

using bamboo::Element;
using bamboo::Ui;

[[nodiscard]] Element label(std::string_view words, Color colour, float size = kTextSize);
// How much room these words need as a label, in lines of at most `most`; 0 is
// one line. What label() shows is measured, or the end of a name is cut: the
// picture of a sign that nobody can see takes room too, and bamboui's short
// measure() reads the signs in `__init__.py` as "bold" and leaves them out.
[[nodiscard]] bamboo::txt::Metrics room_for(std::string_view words, float size = kTextSize, float most = 0);
// As wide as its words, `most` at most. A label with max_w() keeps the room of
// all its words, so a long name has a hole behind its dots.
[[nodiscard]] Element label_up_to(float most, std::string_view words, Color colour, float size = kTextSize);

struct Button {
    std::string words;
    std::string icon;       // before the words
    bool main = false;      // the one filled button of a screen
    bool enabled = true;
    std::string tip;        // shown when the pointer rests on it
    std::function<void()> click;
    bool risky = false;     // it deletes something: red
    bool small = false;     // for a line of text or a row
    bool raised = false;    // it stands on something that floats
    bool quiet = false;     // only words until the pointer is on it: a way to another place
};
[[nodiscard]] Element button(Ui& ui, const Button& button);
// A square button with only an icon. `tip` says what it does, for everybody.
// Five parameters, as each call reads well in this order; what needs more is a Button.
[[nodiscard]] Element icon_button(Ui& ui, std::string_view icon, std::string_view tip, std::function<void()> click, bool on = false);

// Says what an element is when the pointer rests on it. It uses the element's
// on_hover_enter and on_hover_leave.
void tip(Ui& ui, Element& element, std::string words);

// A key as it is printed on the keyboard: key_cap("Ctrl K"). `raised` is for
// things that float (menus, the suggestion list), where the cap needs more contrast.
[[nodiscard]] Element key_cap(std::string_view words, bool raised = false);
// A small number on the top right corner of the element it is added to.
[[nodiscard]] Element badge(std::string_view words);
// A thin line between two groups, as wide as its parent.
[[nodiscard]] Element line_between();

struct Field {
    std::string key;   // unique in the window; also what focus_edit() takes
    std::string value;
    std::string hint;  // shown while it is empty
    std::string icon;
    bool many_lines = false;
    float height = 29;
    std::function<void(const std::string&)> change;
    std::function<void()> enter;  // Ctrl+Enter when it has many lines
    std::function<void()> escape;
    bool clears = false;          // Escape, or the small cross, empties it first
    std::string problem;          // red border; the caller shows the words
    // Sees every key before the field does. True = the key was for the caller,
    // such as an arrow that moves in the list under a search field.
    std::function<bool(int key, int mods)> look_at_key;
};
[[nodiscard]] Element field(Ui& ui, const Field& field);
// Puts new text into a field, also while somebody types in it, gives it the
// keyboard and selects from byte `from` to `to`. The caller's own value has to change too.
// Five parameters: the last two are one thing, a part of the text.
void fill_field(Ui& ui, const std::string& key, const std::string& text, std::size_t from, std::size_t to);

[[nodiscard]] Element check_box(Ui& ui, bool on, std::string_view words, std::function<void(bool)> change);

// A choice between a few words, next to each other.
[[nodiscard]] Element choice(Ui& ui, const std::vector<std::string>& options, int chosen, std::function<void(int)> change);

// One line of a list: files, search results, changes, commands. Every list
// uses it, so all have the same height, spaces and colours. What is added with
// child() comes after the note, at the right end.
struct Row {
    std::string words;
    std::string icon;       // a line icon, or
    std::string file;       // the drawing of this file's type
    std::string place;      // weak, right after the words: the folder of a file
    std::string note;       // small and weak, at the right end
    float indent = kRowRoom;       // before the icon
    bool chosen = false;
    bool keyboard = false;  // the list has the keyboard and it is on this row
    bool raised = false;    // the list floats: a menu, the palette
    bool strong = false;    // full colour although it is not chosen, for folders
    bool pale = false;      // can be passed over: what Git leaves out, a hint. It can still be read
    // Parts of the words that match what was typed: first byte and the one after the last.
    std::vector<std::pair<std::size_t, std::size_t>> marks;
    std::function<void()> click;
    std::function<void()> double_click;
    std::function<void(float x, float y)> menu; // right click, window pixels: what open_menu() takes
};
[[nodiscard]] Element row(Ui& ui, const Row& row);

// A column that scrolls. The thin bar shows only when there is more than fits.
[[nodiscard]] Element scroll_area(std::string_view key);
// For a list, when all its rows are in its area: the bar stands beside them, in
// the room that is free there, and not over their ends, where shortcuts and
// numbers are. What comes back is as wide as the rows; what the list itself
// should do, such as keys, belongs there.
[[nodiscard]] Element bar_beside(Element area, float room = kScrollRoom);
// What a view shows while it has nothing: a drawing, a sentence, maybe a button.
[[nodiscard]] Element empty_state(Ui& ui, std::string_view icon, std::string_view words);
[[nodiscard]] Element empty_state(Ui& ui, std::string_view icon, std::string_view words, const Button& button);
// How far something is, from 0 to 1. Below 0 = nobody knows, but it goes on.
[[nodiscard]] Element progress_line(float part);

struct MenuItem {
    std::string words;    // empty = a line between two groups
    std::string shortcut; // "Ctrl S"
    std::string icon;
    bool enabled = true;
    bool risky = false;   // deletes something
    std::function<void()> run;
    bool on = false;      // a check mark: this is chosen now
};
// Opens a menu at a place in the window. One at a time; closes by itself.
void open_menu(float x, float y, std::vector<MenuItem> items);
// For a button near the right side of the window: the menu ends where the
// button ends. Only the menu itself knows how wide its words make it.
void open_menu_ending_at(float right, float y, std::vector<MenuItem> items);

struct Question {
    std::string title;
    std::string body;
    std::vector<Button> answers; // the main one is chosen with Enter
    // Asks for a short text too when set; answers read it with answer_text().
    bool wants_text = false;
    std::string text;
    std::string hint;
    // What is wrong with the text, empty when it is fine. The main answer waits until it is.
    std::function<std::string(const std::string&)> check;
};
// Opens a question over the window. It closes before the chosen answer runs;
// Escape closes it without an answer.
void ask(Question question);
[[nodiscard]] const std::string& answer_text();
void close_question();

// A short message at the bottom right that goes away by itself.
void say(std::string words, bool problem = false);
// The same with something to press, such as "Undo".
void say_with_action(std::string words, bool problem, std::string action, std::function<void()> run);

// True while a menu or a question is open or keys are taken; shortcuts wait then.
[[nodiscard]] bool overlay_open();

// From now on every key goes to `got` and nowhere else, for as long as the
// element named `place` is on the screen: somebody chooses keys for a command.
void take_keys(std::string place, std::function<void(const bamboo::GlobalKeyEvent&)> got);
void stop_taking_keys();
// The open menu, question, message and tip. The window puts it on top of all.
[[nodiscard]] Element overlays(Ui& ui);
// Closes all of them: another folder is opened, and they were about the old one.
void close_overlays();

// Moves the keyboard to the next control, or back. A view that has the keyboard
// for itself (a tree, a list) calls it for Tab.
void next_control(Ui& ui, bool back);
// The first control inside the element with this key gets the keyboard.
void first_control(Ui& ui, std::string_view area);

// Something opened that asks for the keyboard only when it is built: what is
// typed until then waits, and arrives there. After fill_field(), focus_edit()
// and request_focus() it does so by itself.
void hold_typing();

// bamboui calls on_hover_enter again after every build. A list that follows
// the arrow keys and the pointer asks moved() first; otherwise a pointer that
// only rests on a row takes the choice back after every arrow key.
class PointerWatch {
public:
    [[nodiscard]] bool moved(const Ui& ui);

private:
    float m_x = -1;
    float m_y = -1;
};

} // namespace guoi::look
