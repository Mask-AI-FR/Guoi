#include "editor/batch.hpp"
#include "editor/line_commands.hpp"
#include "editor/words.hpp"
#include "text/columns.hpp"

#include <cwctype>
#include <locale.h>
#include <string>

namespace guoi::editor {

namespace {

// The plain C locale only knows A to Z. "C.UTF-8" is part of glibc and knows
// all letters; without it accents simply stay as they are.
locale_t letters() {
    static const locale_t locale = newlocale(LC_CTYPE_MASK, "C.UTF-8", nullptr);
    return locale;
}

std::string with_case(const std::string& bytes, bool upper) {
    std::string out;
    for (std::size_t at = 0; at < bytes.size();) {
        const text::Decoded next = text::decode(bytes, at);
        const auto letter = static_cast<wint_t>(next.codepoint);
        if (letter < 0x80 || !letters()) out += text::encode(static_cast<char32_t>(upper ? std::towupper(letter) : std::towlower(letter)));
        else out += text::encode(static_cast<char32_t>(upper ? towupper_l(letter, letters()) : towlower_l(letter, letters())));
        at += static_cast<std::size_t>(next.bytes);
    }
    return out;
}

} // namespace

void change_case(Pane& pane, bool upper) {
    pane.act([&] {
        Batch batch;
        for (const Cursor& cursor : std::vector<Cursor>(pane.document.cursors())) {
            std::size_t from = cursor.from();
            std::size_t to = cursor.to();
            const bool word = cursor.empty();
            if (word) {
                const text::Position place = pane.text().position(cursor.head);
                const WordRange range = word_at(pane.layout.line(place.line).bytes(), place.column);
                from = pane.text().line_start(place.line) + static_cast<std::size_t>(range.from);
                to = pane.text().line_start(place.line) + static_cast<std::size_t>(range.to);
            }
            std::string changed = with_case(pane.text().slice(from, to), upper);
            const std::size_t size = changed.size();
            if (word) batch.put(from, to - from, std::move(changed), {cursor.head - from, cursor.head - from});
            else batch.put(from, to - from, std::move(changed), {cursor.head > cursor.anchor ? 0 : size, cursor.head > cursor.anchor ? size : 0});
        }
        batch.run(pane);
    });
}

} // namespace guoi::editor
