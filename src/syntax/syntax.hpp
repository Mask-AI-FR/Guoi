// Colours, folds and functions of one open file. Parsing happens on a helper
// thread; until it is done, the last known colours move along with the text.
#pragma once

#include "syntax/language.hpp"
#include "text/text.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace guoi::syntax {

enum class Kind : std::uint8_t {
    plain, keyword, function, type, string, number, constant, variable, property, parameter,
    decorator, tag, attribute, comment, punctuation, heading, link, strong, emphasis, added, removed, error
};

// Bytes of one line, from the first to before the last.
struct Span {
    int from = 0;
    int to = 0;
    Kind kind = Kind::plain;
    friend bool operator==(const Span&, const Span&) = default;
};

// A part of the file that can be folded: the first line stays visible.
struct Fold {
    int first_line = 0;
    int last_line = 0;
    friend bool operator==(const Fold&, const Fold&) = default;
};

enum class SymbolKind : std::uint8_t { function, method, type, constant, variable, module, heading, other };

struct Symbol {
    std::string name;
    SymbolKind kind = SymbolKind::other;
    text::Range name_range;
    int first_line = 0;
    int last_line = 0;
    int depth = 0; // 0 for the outer ones
};

class Syntax {
public:
    // `ready` runs on the window thread each time new colours are there.
    Syntax(const Language& language, std::function<void()> ready);
    ~Syntax();
    Syntax(const Syntax&) = delete;
    Syntax& operator=(const Syntax&) = delete;

    [[nodiscard]] const Language& language() const;

    // A whole new text.
    void reset(const text::Text& text);
    // One edit, as Document reports it.
    void changed(const text::Text& now, const std::vector<text::Change>& changes);

    // What is known now. None of these waits.
    [[nodiscard]] const std::vector<Span>& line(int number) const;
    [[nodiscard]] const std::vector<Fold>& folds() const;     // ordered by first line, which no two of them share
    [[nodiscard]] const std::vector<Symbol>& symbols() const; // ordered by first line
    // The two brackets that belong together, when `at` is next to one of them.
    [[nodiscard]] std::optional<std::pair<text::Range, text::Range>> brackets(text::Position at) const;
    // The colour of the sign that begins at this place. Plain at the end of a line.
    [[nodiscard]] Kind kind_at(text::Position at) const;
    // The next bigger piece of code around a range: word, call, line, block...
    [[nodiscard]] text::Range grow(text::Range range) const;

private:
    struct State;
    std::shared_ptr<State> m_state;
};

// Colours for a text that is shown once, one list per line. Slow: helper threads only.
[[nodiscard]] std::vector<std::vector<Span>> colour(const Language& language, const text::Text& text);

} // namespace guoi::syntax
