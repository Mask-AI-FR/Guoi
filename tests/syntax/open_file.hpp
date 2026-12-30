// An open file as the editor keeps it, for the tests of colours, folds and
// functions.
#pragma once

#include "platform/tasks.hpp"
#include "syntax/syntax.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::test {

using Coloured = std::vector<std::vector<syntax::Span>>;

struct OpenFile {
    explicit OpenFile(std::string_view language, std::string_view start)
        : colours(syntax::language_by_id(language), [this] { ++news; }), text(start) {
        colours.reset(text);
    }

    void edit(std::size_t at, std::size_t removed, std::string_view inserted) {
        const auto [now, change] = text.apply({at, removed, std::string(inserted)});
        text = now;
        colours.changed(text, {change});
    }

    // Every line, as somebody sees them who scrolls through the file.
    Coloured all() {
        for (int i = 0; i < 3; ++i) {
            for (int line = 0; line < text.line_count(); ++line) (void)colours.line(line);
            platform::settle();
        }
        Coloured out;
        for (int line = 0; line < text.line_count(); ++line) out.push_back(colours.line(line));
        return out;
    }

    // Where `word` begins for the first time, at or behind a line.
    text::Position find(std::string_view word, int line = 0) const {
        const std::size_t at = text.str().find(word, text.line_start(line));
        return text.position(at);
    }

    // The kind of the first place where `word` stands in a line.
    syntax::Kind kind(int line, std::string_view word) const {
        const auto at = static_cast<int>(text.line(line).find(word));
        return colours.kind_at({line, at});
    }

    // "method cost 8-10" for each part, with two spaces per level.
    std::string parts() const {
        constexpr const char* kNames[] = {"function", "method", "type", "constant", "variable", "module", "heading", "other"};
        std::string out;
        for (const syntax::Symbol& symbol : colours.symbols()) {
            out += std::string(static_cast<std::size_t>(symbol.depth) * 2, ' ') + kNames[static_cast<int>(symbol.kind)] + " " + symbol.name + " " +
                   std::to_string(symbol.first_line + 1) + "-" + std::to_string(symbol.last_line + 1) + "\n";
        }
        return out;
    }

    // "2-5 7-9": the lines as somebody counts them.
    std::string folds() const {
        std::string out;
        for (const syntax::Fold& fold : colours.folds()) {
            out += (out.empty() ? "" : " ") + std::to_string(fold.first_line + 1) + "-" + std::to_string(fold.last_line + 1);
        }
        return out;
    }

    int news = 0;
    syntax::Syntax colours;
    text::Text text;
};

// Names of values have kinds of their own, all in the colour of the text.
inline bool looks_plain(syntax::Kind kind) {
    using syntax::Kind;
    return kind == Kind::plain || kind == Kind::variable || kind == Kind::property || kind == Kind::parameter;
}

// What somebody can see of the colours: a space has none.
inline Coloured visible(const Coloured& rows, const text::Text& text) {
    Coloured out(rows.size());
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const std::string words = text.line(static_cast<int>(i));
        for (syntax::Span span : rows[i]) {
            while (span.from < span.to && words[static_cast<std::size_t>(span.from)] == ' ') ++span.from;
            while (span.from < span.to && words[static_cast<std::size_t>(span.to) - 1] == ' ') --span.to;
            if (span.from < span.to) out[i].push_back(span);
        }
    }
    return out;
}

inline std::string first_difference(const Coloured& a, const Coloured& b) {
    for (std::size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
        if (a[i] != b[i]) return "line " + std::to_string(i + 1);
    }
    return a.size() == b.size() ? "" : "another number of lines";
}

} // namespace guoi::test
