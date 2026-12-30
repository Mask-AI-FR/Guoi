#include "editor/view.hpp"

#include "editor/commands.hpp"
#include "editor/drawing.hpp"
#include "editor/find_bar.hpp"
#include "editor/input_method.hpp"
#include "editor/keyboard.hpp"
#include "editor/pane.hpp"
#include "editor/pointer.hpp"
#include "editor/snippet_insert.hpp"
#include "editor/typing.hpp"
#include "look/tokens.hpp"
#include "platform/tasks.hpp"
#include "text/columns.hpp"
#include "text/encoding.hpp"

#include <bamboo/ui/scroll.hpp>

#include <algorithm>

namespace guoi::editor {

using bamboo::div;
using bamboo::Element;
using bamboo::pct;
using bamboo::px;

struct View::State {
    std::shared_ptr<Pane> pane;
};

View::View(std::string key, Document& document, syntax::Syntax& syntax)
    : m_state(std::make_unique<State>(State{std::make_shared<Pane>(*this, key, document, syntax)})) {}
View::~View() = default;

namespace {

void prepare(Pane& pane, bamboo::Ui& ui) {
    pane.ui = &ui;
    pane.resting.drawn(ui);
    if (pane.layout.lines_kept() > 2000) pane.layout.forget_lines();
    pane.keep_place([&] {
        pane.screen.measure(ui, pane.options.font_size);
        pane.layout.set_shape(std::max(pane.options.tab_size, 1), pane.options.wrap ? pane.screen.cells_across() : 0);
        pane.layout.refresh_folds(pane.syntax.folds());
    });
    if (pane.find_bar.open) pane.finding.refresh(pane);
    pane.screen.set_room_above(find_bar_height(pane));
    pane.screen.settle();
    if (std::exchange(pane.wants_focus, false)) ui.request_focus(pane.key);
}

Element scrolled(Pane& pane) {
    bamboo::ScrollOptions options;
    options.enabled = true;
    options.reserve_space = false;
    options.min_thumb = 32;
    // The room above for the find bar makes even a short text a little longer
    // than the window; a scroll bar for that would tell nobody anything.
    if (pane.screen.all_seen()) options.mode = bamboo::ScrollbarMode::Hidden;
    Element out = div().flex_col().grow(1).shrink(1).min_h(px(0)).full_width().scroll_options(options).cursor(bamboo::Cursor::Arrow);
    out.scroll_key(pane.screen.scroll_key()).virtualized().virtual_row_height(pane.screen.sizes().row);
    out.virtual_overscan_rows(static_cast<float>(Screen::kSpareRows) - 2);
    out.on_scroll(pane.callback([](Pane& at, float top, float, float, float) {
        at.resting.stop(at);
        at.cards.scrolled_to(top);
    }));
    const float height = pane.screen.content_height();
    Element content = div().full_width().h(px(height)).shrink(0).cursor(bamboo::Cursor::IBeam);
    content.child(draw_rows(scene_of(pane)));
    out.child(std::move(content));
    return out;
}

void listen(Pane& pane, Element& code) {
    code.on_layout(pane.callback([](Pane& at, bamboo::Rect area) {
        if (at.screen.set_area(area, at.caret())) platform::repaint();
    }));
    code.on_key(pane.callback([](Pane& at, int key, int, int mods) { return press_key(at, key, mods); }));
    code.on_char(pane.callback([](Pane& at, unsigned codepoint) {
        type_text(at, text::encode(codepoint));
        return true;
    }));
    code.on_pointer_down(pane.callback([](Pane& at, float x, float y) { press_pointer(at, x, y); }));
    code.on_pointer_move(pane.callback([](Pane& at, float x, float y) { move_pointer(at, x, y); }));
    code.on_pointer_up(pane.callback([](Pane& at, float, float) { release_pointer(at); }));
    code.on_right_click(pane.callback([](Pane& at, float x, float y) { press_right(at, x, y); }));
    code.on_pointer_button(pane.callback([](Pane& at, int button, int action, int, float x, float y) {
        constexpr int kMiddle = 2;
        constexpr int kPressed = 1;
        if (button != kMiddle) return false;
        if (action == kPressed) press_middle(at, x, y);
        return true; // else the window would start to scroll
    }));
    code.on_wheel(pane.callback([](Pane& at, float dx, float dy) { return turn_wheel(at, dx, dy); }));
    code.on_hover_move(pane.callback([](Pane& at, float x, float y) { at.resting.move(at, x, y); }));
    code.on_hover_leave(pane.callback([](Pane& at) { at.resting.leave(at); }));
    listen_to_input_method(pane, code);
}

Element code_area(Pane& pane) {
    Element code = div().flex_col().grow(1).shrink(1).min_h(px(0)).full_width().clip().bg(look::tokens().slab);
    code.key(pane.key).focusable();
    listen(pane, code);
    code.child(scrolled(pane));
    if (const bamboo::Rect thumb = sideways_thumb(pane); thumb.w > 0) {
        code.child(div().absolute().left(thumb.x).top(thumb.y).w(px(thumb.w)).h(px(thumb.h)).rounded(2).bg(bamboo::with_alpha(look::tokens().soft, 0.4f)).cursor(bamboo::Cursor::Arrow));
    }
    return code;
}

} // namespace

Element View::build(bamboo::Ui& ui) {
    Pane& pane = *m_state->pane;
    prepare(pane, ui);
    Element frame = div().flex_col().grow(1).shrink(1).min_w(px(0)).min_h(px(0)).size_full();
    frame.child(code_area(pane));
    draw_find_bar(pane, frame);
    pane.cards.draw(pane, frame);
    return frame;
}

void View::focus() { m_state->pane->take_keyboard(); }

bool View::focused() const { return m_state->pane->focused(); }

void View::set_options(const Options& options) {
    m_state->pane->options = options;
    platform::repaint();
}

text::Position View::caret() const { return m_state->pane->caret(); }

text::Range View::selection() const {
    const Pane& pane = *m_state->pane;
    return {pane.text().position(pane.main_cursor().from()), pane.text().position(pane.main_cursor().to())};
}

std::string View::selected_text() const {
    const Pane& pane = *m_state->pane;
    return pane.text().slice(pane.main_cursor().from(), pane.main_cursor().to());
}

void View::select(text::Range range) {
    Pane& pane = *m_state->pane;
    pane.act([&] {
        pane.run.stop();
        pane.document.set_cursors({{pane.text().offset(range.start), pane.text().offset(range.end)}});
    }, Screen::Reveal::middle);
    // Also when the caret was there already: the text may be scrolled away.
    pane.layout.reveal(pane.caret().line);
    pane.screen.reveal(pane.caret(), Screen::Reveal::middle);
}

const syntax::Syntax& View::syntax() const { return m_state->pane->syntax; }

int View::first_line() const {
    const Pane& pane = *m_state->pane;
    return pane.layout.row(pane.screen.top_row()).line;
}

void View::scroll_to_line(int line) {
    m_state->pane->screen.reveal({std::max(line, 0), 0}, Screen::Reveal::top);
    platform::repaint();
}

void View::insert(std::string_view text) { put_text(*m_state->pane, text::cleaned(text)); }

void View::insert_snippet(text::Range replaced, std::string_view snippet, const std::vector<std::pair<text::Range, std::string>>& also) {
    std::vector<std::pair<text::Range, std::string>> others;
    for (const auto& [range, words] : also) others.emplace_back(range, text::cleaned(words));
    editor::insert_snippet(*m_state->pane, replaced, text::cleaned(snippet), others);
}

void View::apply(const std::vector<std::pair<text::Range, std::string>>& edits) {
    Pane& pane = *m_state->pane;
    std::vector<text::Edit> changes;
    for (const auto& [range, text] : edits) {
        const std::size_t start = pane.text().offset(range.start);
        const std::size_t end = pane.text().offset(range.end);
        changes.push_back({std::min(start, end), std::max(start, end) - std::min(start, end), text::cleaned(text)});
    }
    const bool caret_seen = pane.screen.sees(pane.caret());
    pane.act([&] { pane.change(std::move(changes), {}); }, Screen::Reveal::none);
    if (caret_seen) pane.screen.keep_seen(pane.caret());
}

void View::set_marks(std::vector<Mark> marks) {
    m_state->pane->marks.set(std::move(marks));
    platform::repaint();
}

const std::vector<Mark>& View::marks() const { return m_state->pane->marks.all(); }

void View::show_card(std::string_view id, Card card) {
    m_state->pane->cards.show(id, std::move(card));
    platform::repaint();
}

void View::hide_card(std::string_view id) {
    if (m_state->pane->cards.hide(id)) platform::repaint();
}

bool View::card_shown(std::string_view id) const { return m_state->pane->cards.shown(id); }
std::vector<keys::Command> View::commands() { return commands_of(*m_state->pane); }

} // namespace guoi::editor
