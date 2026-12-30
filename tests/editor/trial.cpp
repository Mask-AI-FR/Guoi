// The code area alone in a window: guoi_editor_trial <file> [light] [wrap] [slow] [extras]
// `slow` makes every drawing take its time, as on a busy computer.
// `extras` adds what other parts bring: suggestions for words with a c, help
// where the pointer rests and behind a "(", underlined places, and an area below
// the code.
#include "editor/view.hpp"
#include "look/widgets.hpp"
#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "support/trial.hpp"
#include "text/encoding.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

using namespace guoi;

namespace {

bamboo::Element card(const std::vector<std::string>& words) {
    bamboo::Element out = bamboo::div().flex_col().size_full().bg(look::tokens().raise).border(1, look::tokens().edge).rounded(9).p(6);
    for (const std::string& one : words) {
        bamboo::Element row = bamboo::div().flex_row().items_center().h(bamboo::px(30)).pl(8);
        row.child(bamboo::text(one).font_family(look::kCodeFont).text_size(12.5f).text_color(look::tokens().text));
        out.child(std::move(row));
    }
    return out;
}

void show_suggestions(editor::View& view, const text::Text& text) {
    const text::Position caret = view.caret();
    const std::string before = text.line(caret.line).substr(0, static_cast<std::size_t>(caret.column));
    std::size_t start = before.size();
    while (start > 0 && std::isalpha(static_cast<unsigned char>(before[start - 1])) != 0) --start;
    std::vector<std::string> fitting;
    for (const std::string word : {"case", "cash", "category", "cents", "change", "cheapest", "close", "cost", "count", "customer"}) {
        if (start < before.size() && word.starts_with(before.substr(start))) fitting.push_back(word);
    }
    if (fitting.empty()) return view.hide_card("list");
    const float height = 14 + 30 * static_cast<float>(fitting.size());
    view.show_card("list", {{caret.line, static_cast<int>(start)}, false, 300, height, [fitting](bamboo::Ui&) { return card(fitting); }, -15});
}

void add_extras(editor::View& view, const editor::Document& document) {
    const text::Text& text = document.text();
    using Level = editor::Mark::Level;
    std::vector<editor::Mark> marks;
    for (int line = 0; line < std::min(text.line_count(), 60); line += 5) {
        const int size = static_cast<int>(text.line(line).size());
        if (size > 8) marks.push_back({{{line, 4}, {line, 8}}, static_cast<Level>(line / 5 % 4), "an example", "trial", ""});
    }
    view.set_marks(std::move(marks));
    view.on_typed = [&view, &document](std::string_view typed) {
        if (typed == ")") view.hide_card("arguments");
        if (typed == "(") view.show_card("arguments", {view.caret(), true, 340, 44, [](bamboo::Ui&) { return card({"what goes into the brackets"}); }, -15});
        show_suggestions(view, document.text());
    };
    view.on_rest = [&view](text::Position at) {
        view.show_card("help", {at, true, 260, 44, [](bamboo::Ui&) { return card({"what this is"}); }, -15});
    };
    view.on_leave = [&view] { view.hide_card("help"); };
    view.before_key = [&view](int key, int) {
        if (key != keys::kEscape || !view.card_shown("list")) return false;
        view.hide_card("list");
        return true;
    };
}

} // namespace

int main(int count, char** words) {
    const std::vector<std::string> args(words + 1, words + count);
    if (args.empty()) {
        std::cerr << "guoi_editor_trial <file> [light] [wrap] [slow] [extras]\n";
        return 2;
    }
    const auto has = [&args](std::string_view word) { return std::find(args.begin() + 1, args.end(), word) != args.end(); };
    const auto bytes = platform::read_file(args.front());
    if (!bytes) {
        std::cerr << args.front() << " cannot be read\n";
        return 1;
    }
    const text::Loaded loaded = text::from_bytes(*bytes);
    editor::Document document(loaded.text);
    syntax::Syntax syntax(syntax::language_for(args.front()), [] { platform::repaint(); });
    syntax.reset(document.text());
    document.listen([&syntax](const text::Text& now, const auto& changes) { syntax.changed(now, changes); });
    editor::View view("trial", document, syntax);
    editor::Options options;
    options.wrap = has("wrap");
    view.set_options(options);
    view.on_zoom = [&view, &options](int steps) {
        options.font_size = std::clamp(options.font_size + static_cast<float>(steps), 8.0f, 30.0f);
        view.set_options(options);
    };
    if (has("extras")) add_extras(view, document);
    view.focus();
    const bool below = has("extras");
    const auto pause = std::chrono::milliseconds(has("slow") ? 300 : 0);
    const look::Shade shade = has("light") ? look::Shade::light : look::Shade::dark;
    return test::run_trial({[&view, shade, below, pause, first = true](bamboo::Ui& ui) mutable {
                                std::this_thread::sleep_for(pause);
                                if (std::exchange(first, false)) look::choose(shade, look::Accent::green);
                                bamboo::Element out = bamboo::div().flex_col().grow(1).min_h(bamboo::px(0)).bg(look::tokens().slab);
                                out.child(view.build(ui));
                                if (below) out.child(bamboo::div().h(bamboo::px(200)).shrink(0).full_width().bg(look::tokens().frame));
                                return out;
                            },
                            [&view] { return view.commands(); },
                            [&view] { return view.focused() ? keys::Holder::code : keys::Holder::other; }});
}
