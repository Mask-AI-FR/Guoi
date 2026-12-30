#include "editor/indent.hpp"

#include "editor/pairs.hpp"
#include "editor/words.hpp"

#include <algorithm>
#include <array>

namespace guoi::editor {

namespace {

using syntax::Kind;

bool is_one_of(std::string_view word, std::initializer_list<std::string_view> words) { return std::find(words.begin(), words.end(), word) != words.end(); }

bool ends_blocks_by_indent(std::string_view language) { return is_one_of(language, {"python", "yaml", "nim", "gdscript"}); }

bool has_tags(std::string_view language) {
    return is_one_of(language, {"html", "xml", "vue", "svelte", "javascriptreact", "typescriptreact", "jsx", "tsx", "php"});
}

// The text without the spaces and the comment at its end.
std::string_view without_comment(const Pane& pane, int line, std::string_view before) {
    while (!before.empty()) {
        const int column = static_cast<int>(before.size()) - 1;
        const bool space = before.back() == ' ' || before.back() == '\t';
        if (!space && pane.syntax.kind_at({line, column}) != Kind::comment) break;
        before.remove_suffix(1);
    }
    return before;
}

// `<div class="a">`, but not `</div>`, `<br>`, `<img />` or `a > b`.
bool opens_tag(std::string_view before) {
    if (before.empty() || before.back() != '>' || before.ends_with("/>") || before.ends_with("=>")) return false;
    const std::size_t start = before.rfind('<');
    if (start == std::string_view::npos || start + 1 >= before.size()) return false;
    const std::string_view name = before.substr(start + 1, before.find_first_of(" \t>", start) - start - 1);
    if (name.empty()) return true; // <> of React
    if (!is_word_letter(static_cast<unsigned char>(name.front()))) return false;
    return !is_one_of(name, {"br", "hr", "img", "input", "link", "meta", "area", "base", "col", "embed", "source", "track", "wbr"});
}

} // namespace

std::string indent_step(const Options& options) {
    return options.tabs ? std::string(1, '\t') : std::string(static_cast<std::size_t>(std::max(options.tab_size, 1)), ' ');
}

std::string_view indent_of(std::string_view line) { return line.substr(0, std::min(line.find_first_not_of(" \t"), line.size())); }

bool in_words(const Pane& pane, text::Position place) {
    if (place.column == 0) return false;
    const Kind before = pane.syntax.kind_at({place.line, place.column - 1});
    if (before != Kind::string && before != Kind::comment) return false;
    const std::string& line = pane.layout.line(place.line).bytes();
    const auto column = static_cast<std::size_t>(place.column);
    if (column < line.size()) return pane.syntax.kind_at(place) == before;
    // At the end of the line a comment goes on, and so does a string that has
    // no closing quote yet.
    return before == Kind::comment || column > line.size() || !is_quote(line[column - 1]);
}

Opened opened_by(const Pane& pane, text::Position place, std::string_view before, std::string_view after) {
    const std::string_view code = without_comment(pane, place.line, before);
    const std::string_view language = pane.syntax.language().id;
    if (code.empty()) return {};
    after.remove_prefix(indent_of(after).size());
    if (pane.syntax.kind_at({place.line, static_cast<int>(code.size()) - 1}) == Kind::string) return {};
    if (const char closing = closing_of(code.back()); closing != '\0' && !is_quote(closing)) {
        return {true, !after.empty() && after.front() == closing};
    }
    if (code.back() == ':' && ends_blocks_by_indent(language)) return {true, false};
    if (has_tags(language) && opens_tag(code)) return {true, after.starts_with("</")};
    return {};
}

std::string indent_of_opening(const Pane& pane, std::size_t place, char closing, bool& found) {
    // Far enough for any block somebody can see; a longer way would be a pause.
    constexpr std::size_t kFar = 50000;
    const char opening = opening_of(closing);
    const std::size_t start = place > kFar ? place - kFar : 0;
    const std::string before = pane.text().slice(start, place);
    int open = 0;
    found = false;
    for (std::size_t at = before.size(); at-- > 0;) {
        if (before[at] == closing) ++open;
        if (before[at] != opening || open-- > 0) continue;
        found = true;
        const std::string line = pane.text().line(pane.text().line_at(start + at));
        return std::string(indent_of(line));
    }
    return {};
}

} // namespace guoi::editor
