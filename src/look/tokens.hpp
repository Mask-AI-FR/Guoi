// Every colour and size of the app, once. Views read these and never write a
// colour of their own.
#pragma once

#include "syntax/syntax.hpp"

#include <bamboo/ui/color.hpp>

#include <string_view>

namespace guoi::look {

using bamboo::Color;

enum class Shade { dark, light };
enum class Accent { green, blue };

struct Tokens {
    Color frame;  // around the code: title bar, side bar, status bar
    Color slab;   // behind the code
    Color raise;  // chosen rows, small buttons
    Color pick;   // buttons on a raised surface, and what is chosen there
    Color lift;   // what floats over the rest: lists, menus, cards, tips
    Color lift_pick; // the chosen line there
    Color line;   // thin lines between areas
    Color edge;   // borders of the window and of things that float
    Color text;
    Color soft;   // less important text
    Color faint;  // hints, line numbers
    Color band;   // the line the caret is on
    Color stem;   // the bar beside the line numbers
    Color here;   // the accent on lines and the caret
    Color mark;   // the accent for words: typed letters in a list, small numbers
    Color lead;   // the small bar beside a chosen row and under the active tab
    Color folder; // folder icons in a list
    Color solid;  // the accent as a background: the main button
    Color on_solid;
    Color select; // selected text
    Color found;  // search matches
    Color found_now; // the match you are at
    Color same;   // other places of the selected word, very quiet
    Color pair;   // behind two brackets that belong together
    Color added, added_word, added_sign;
    Color removed, removed_word, removed_sign;
    Color error, warning, info;
    Color shadow;
    Color danger; // behind the words of a button that deletes something
    Color dim;    // over the window while a question is open
};

[[nodiscard]] const Tokens& tokens();
[[nodiscard]] Shade shade();
[[nodiscard]] Accent accent();
[[nodiscard]] std::string_view theme_id();
// Also hands the colours to bamboui's own parts. Unknown names fall back to the default dark theme.
void choose(std::string_view id);
void choose(Shade shade, Accent accent);

[[nodiscard]] Color code_colour(syntax::Kind kind);

// The sixteen colours that programs in a terminal choose by number: black, red,
// green, yellow, blue, magenta, cyan, white, and the bright ones. Letters and
// backgrounds differ: white letters have to be dark on a white screen.
[[nodiscard]] Color terminal_letters(int number);
[[nodiscard]] Color terminal_behind(int number);

// How well one can read `words` on `behind`, both without transparency: 1 is
// not at all, 21 is black on white. Words need 4.5.
[[nodiscard]] float contrast(Color words, Color behind);
// The same colour, made lighter or darker until it can be read there.
[[nodiscard]] Color readable(Color words, Color behind);

// Font family names, loaded by load_fonts().
inline constexpr std::string_view kTextFont = "Inter";
inline constexpr std::string_view kCodeFont = "Obel Mono";
void load_fonts();

inline constexpr float kTitleBar = 46;
inline constexpr float kStatusBar = 29;
inline constexpr float kTabBar = 40;
inline constexpr float kRow = 26;
inline constexpr float kRowRoom = 9; // between the edge of a row and its words
inline constexpr float kScrollBar = 4;  // how wide every scroll bar is
inline constexpr float kScrollRoom = 6; // free beside the rows of a list, for its bar
inline constexpr float kTextSize = 13;
inline constexpr float kSmallText = 12;

} // namespace guoi::look
