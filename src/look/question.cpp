#include "look/question.hpp"

#include "keys/keys.hpp"
#include "look/floating.hpp"
#include "look/keyboard.hpp"
#include "look/tips.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <optional>

namespace guoi::look {

using bamboo::div;
using bamboo::px;

namespace {

constexpr float kWidth = 420;
constexpr float kInside = 20;
constexpr const char* kFieldKey = "look/question/text";

struct Open {
    Question question;
    std::string first_text; // to complain only about what the user wrote
    bool placed = false;    // it was drawn once and has the keyboard
};

std::optional<Open>& open_one() {
    static std::optional<Open> value;
    return value;
}

std::string& text_now() {
    static std::string value;
    return value;
}

std::string complaint() {
    const Question& question = open_one()->question;
    return question.wants_text && question.check ? question.check(text_now()) : std::string();
}

// The filled answer; the last one when no answer is.
const Button* main_answer() {
    const std::vector<Button>& answers = open_one()->question.answers;
    const auto main = std::ranges::find_if(answers, [](const Button& answer) { return answer.main; });
    return main == answers.end() ? &answers.back() : &*main;
}

// Closed first: the answer may ask the next question.
void give_answer(const Button& answer) {
    const std::function<void()> run = answer.click;
    close_question();
    if (run) run();
}

void give_main_answer() {
    const Button answer = *main_answer();
    if (answer.enabled && complaint().empty()) give_answer(answer);
}

// "report.final.py" without its ending, which people rarely want to change. A
// command or a path is no name: of "python3 shop/main.py" it is everything.
std::size_t length_of_name(const std::string& text) {
    if (text.find_first_of(" /") != std::string::npos) return text.size();
    const std::size_t dot = text.rfind('.');
    return dot == std::string::npos || dot == 0 ? text.size() : dot;
}

// A name nobody touched is ready to be typed over, any other goes on at its end.
void put_keyboard_here(Ui& ui) {
    if (!open_one()->question.wants_text) return ui.request_focus(std::string(kQuestionArea));
    const std::size_t end = length_of_name(text_now());
    fill_field(ui, kFieldKey, text_now(), text_now() == open_one()->first_text ? 0 : end, end);
}

void take_keyboard(Ui& ui) {
    open_one()->placed = true;
    hold_keyboard();
    lead_by_keys(false);
    put_keyboard_here(ui);
}

Element sentence(const std::string& words, Color colour, float size, float width) {
    Element out = label(words, colour, size).text_wrap(bamboo::TextWrap::Wrap).line_clamp(0);
    return out.leading(1.45f).w(px(width));
}

Element answers_view(Ui& ui, bool may_answer) {
    Element out = div().flex_row().justify_end().gap(8).pt(6);
    const Button* main = main_answer();
    const auto add = [&](const Button& answer) {
        Button shown = answer;
        shown.enabled = answer.enabled && (&answer != main || may_answer);
        shown.main = &answer == main;
        shown.click = [answer] { give_answer(answer); };
        out.child(button(ui, shown));
    };
    // The main one at the right end, where the eye arrives last.
    for (const Button& answer : open_one()->question.answers) {
        if (&answer != main) add(answer);
    }
    add(*main);
    return out;
}

Element text_part(Ui& ui, const std::string& wrong, float width) {
    const Open& now = *open_one();
    const bool complain = !wrong.empty() && text_now() != now.first_text && !text_now().empty();
    Element out = div().flex_col().gap(6);
    out.child(field(ui, {.key = kFieldKey,
                         .value = text_now(),
                         .hint = now.question.hint,
                         .change = [](const std::string& text) {
                             text_now() = text;
                             platform::repaint();
                         },
                         .problem = complain ? wrong : std::string()}));
    if (complain) out.child(sentence(wrong, tokens().error, kSmallText, width));
    return out;
}

} // namespace

bool question_open() { return open_one().has_value(); }

void ask(Question question) {
    hide_tip();
    if (question.answers.empty()) question.answers.push_back({.words = "OK", .main = true});
    text_now() = question.text;
    open_one() = Open{.question = std::move(question), .first_text = text_now()};
    hold_typing(); // a new name is often typed right after the key that asks for it
    platform::repaint();
}

const std::string& answer_text() { return text_now(); }

void close_question() {
    if (!open_one()) return;
    open_one().reset();
    give_keyboard_back();
    platform::repaint();
}

bool key_in_question(const Ui& ui, int key, int mods) {
    if (key == keys::kEscape) {
        close_question();
        return true;
    }
    if (key != keys::kEnter && key != keys::kNumberPadEnter) return false;
    // Enter on another button presses that one.
    const std::string_view holder = ui.focused_surface_key();
    if (mods == 0 && is_control(holder) && holder != kQuestionArea) return false;
    give_main_answer();
    return true;
}

Element question_view(Ui& ui) {
    if (!open_one()->placed) take_keyboard(ui);
    else keep_keyboard(ui, kQuestionArea, [&ui] { put_keyboard_here(ui); });
    const Tokens& t = tokens();
    const Question& question = open_one()->question;
    const std::string wrong = complaint();
    const float width = std::min(kWidth, ui.width() - 32);
    const float inside = width - 2 * kInside - 2;
    Element card = floating_box(width, 12).bg(t.frame).p(kInside).pb(16).gap(10);
    card.key(kQuestionArea).focusable();
    card.child(sentence(question.title, t.text, 15, inside).font_weight(bamboo::FontWeight::SemiBold));
    if (!question.body.empty()) card.child(sentence(question.body, t.soft, kTextSize, inside));
    if (question.wants_text) card.child(text_part(ui, wrong, inside));
    card.child(answers_view(ui, wrong.empty()));

    // A little above the middle, where the eye looks for the middle.
    Element out = catcher(ui.width(), ui.height()).bg(t.dim).flex_col().items_center();
    out.child(div().h(bamboo::pct(26)).shrink(1));
    return out.child(std::move(card));
}

} // namespace guoi::look
