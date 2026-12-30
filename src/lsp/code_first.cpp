#include "lsp/code_first.hpp"

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>
#include <utility>

namespace guoi::lsp {

namespace {

using Kind = Passage::Kind;
using Signs = std::vector<std::string>;

// Names and numbers in one piece, every other sign alone, no spaces: a long
// line of code is broken in other places than the words about it.
void add_signs(Signs& out, std::string_view code) {
    bool in_name = false;
    for (const char c : code) {
        const auto byte = static_cast<unsigned char>(c);
        const bool of_name = std::isalnum(byte) != 0 || c == '_' || byte >= 0x80;
        if (of_name && in_name) out.back() += c;
        else if (std::isspace(byte) == 0) out.emplace_back(1, c);
        in_name = of_name;
    }
}

Signs signs_of(const Passage& passage) {
    std::string code;
    for (const std::vector<Piece>& line : passage.lines) {
        for (const Piece& piece : line) code += piece.words;
        code += '\n';
    }
    Signs out;
    add_signs(out, code);
    return out;
}

bool holds(const Signs& code, std::string_view part) {
    Signs wanted;
    add_signs(wanted, part);
    return std::search(code.begin(), code.end(), wanted.begin(), wanted.end()) != code.end();
}

// "→ `int`", "Type: `int`", "Value = `0`", or an argument: a label and code.
bool is_told(const Passage& passage, const Signs& code) {
    bool any_code = false;
    for (const std::vector<Piece>& line : passage.lines) {
        for (const Piece& piece : line) {
            const bool is_code = piece.look == Piece::Look::code;
            const std::string_view words = std::string_view(piece.words).substr(0, piece.words.find_last_not_of(' ') + 1);
            const bool is_label = words == "→" || words == "Type:" || words == "Value =";
            if (is_code ? !holds(code, words) : !is_label) return false;
            any_code = any_code || is_code;
        }
    }
    return any_code;
}

bool is_title_of_list(const Passage& passage) {
    return passage.kind == Kind::text && passage.lines.size() == 1 && passage.lines.front().size() == 1 && passage.lines.front().front().words == "Parameters:";
}

// clangd's own order: a title, and the only code at the very end, set apart.
bool ends_with_code(const std::vector<Passage>& passages) {
    if (passages.size() < 3 || passages.front().kind != Kind::heading || passages.back().kind != Kind::code) return false;
    return passages[passages.size() - 2].kind == Kind::line;
}

} // namespace

std::vector<Passage> code_first(std::vector<Passage> passages) {
    if (!ends_with_code(passages)) return passages;
    const Signs code = signs_of(passages.back());
    std::vector<Passage> out;
    out.push_back(std::move(passages.back()));
    out.push_back({.kind = Kind::line, .lines = {}, .depth = 0, .mark = {}});
    passages.pop_back();
    // Without the title: the code says what it is, and what it is called.
    for (auto passage = passages.begin() + 1; passage != passages.end(); ++passage) {
        if (passage->kind == Kind::line || is_told(*passage, code)) continue;
        out.push_back(std::move(*passage));
    }
    // A title without its list says nothing.
    for (std::size_t at = out.size(); at-- > 0;) {
        const bool followed = at + 1 < out.size() && out[at + 1].kind == Kind::item;
        if (is_title_of_list(out[at]) && !followed) out.erase(out.begin() + static_cast<std::ptrdiff_t>(at));
    }
    if (out.back().kind == Kind::line) out.pop_back();
    return out;
}

} // namespace guoi::lsp
