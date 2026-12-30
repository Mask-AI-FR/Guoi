#include "editor/input_method.hpp"

#include "editor/typing.hpp"
#include "platform/tasks.hpp"
#include "text/columns.hpp"

#include <bamboo/ime/ImeService.hpp>

#include <algorithm>

namespace guoi::editor {

namespace {

// Input methods look at the words around the caret. A whole file would be far
// too much to hand over at every key.
constexpr std::size_t kAround = 1000;

struct Around {
    std::string text;
    std::size_t start = 0;
};

Around text_around_caret(const Pane& pane) {
    const std::size_t caret = pane.main_cursor().head;
    const std::size_t line = pane.text().line_start(pane.text().line_at(caret));
    const std::size_t start = std::max(line, caret > kAround ? caret - kAround : 0);
    const std::size_t end = std::min(pane.text().line_end(pane.text().line_at(caret)), caret + kAround);
    std::string text = pane.text().slice(start, end);
    std::size_t cut = 0; // never starts inside a character
    while (cut < text.size() && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) ++cut;
    return {text.substr(cut), start + cut};
}

std::size_t step(const std::string& text, std::size_t at, int characters) {
    int place = static_cast<int>(at);
    for (; characters > 0; --characters) place += text::decode(text, static_cast<std::size_t>(place)).bytes;
    for (; characters < 0 && place > 0; ++characters) {
        --place;
        while (place > 0 && (static_cast<unsigned char>(text[static_cast<std::size_t>(place)]) & 0xC0) == 0x80) --place;
    }
    return static_cast<std::size_t>(place);
}

bool remove_around(Pane& pane, int offset, int count) {
    if (count <= 0) return false;
    const Around around = text_around_caret(pane);
    const std::size_t from = step(around.text, pane.main_cursor().head - around.start, offset);
    const std::size_t to = step(around.text, from, count);
    if (to <= from) return false;
    pane.act([&] { pane.change({{around.start + from, to - from, ""}}, {}); });
    return true;
}

} // namespace

std::optional<Composing> composing(const Pane& pane) {
    if (!pane.ui || !pane.ui->ime()) return std::nullopt;
    const auto* preedit = pane.ui->ime()->preedit_for(pane.key);
    if (!preedit || preedit->empty()) return std::nullopt;
    return Composing{{pane.caret().column, preedit->text}, static_cast<int>(std::min<std::size_t>(preedit->cursor, preedit->text.size()))};
}

void listen_to_input_method(Pane& pane, bamboo::Element& code) {
    code.ime_enabled();
    code.on_ime_commit(pane.callback([](Pane& at, std::string_view text) { type_text(at, text); }));
    code.on_ime_reset(pane.callback([](Pane&) { platform::repaint(); }));
    code.on_ime_delete_surrounding(pane.callback([](Pane& at, int offset, int count) { return remove_around(at, offset, count); }));
    // The next two hand their answer back through references, so they cannot use
    // callback(), which copies.
    const std::weak_ptr<Pane> weak = pane.weak_from_this();
    code.on_ime_cursor_rect([weak](float& x, float& y, float& w, float& h) {
        const auto at = weak.lock();
        if (!at || at->screen.area().h <= 0) return false;
        const bamboo::Rect caret = at->screen.rect_of(at->caret());
        x = at->screen.area().x + caret.x;
        y = at->screen.area().y + caret.y;
        w = 1;
        h = caret.h;
        return true;
    });
    code.on_ime_surrounding_text([weak](std::string& text, std::uint32_t& cursor, std::uint32_t& anchor) {
        const auto at = weak.lock();
        if (!at) return false;
        const Around around = text_around_caret(*at);
        const auto inside = [&](std::size_t place) { return static_cast<std::uint32_t>(std::clamp(place, around.start, around.start + around.text.size()) - around.start); };
        cursor = inside(at->main_cursor().head);
        anchor = inside(at->main_cursor().anchor);
        text = around.text;
        return true;
    });
}

} // namespace guoi::editor
