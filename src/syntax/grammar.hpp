// One language's parser and its questions, loaded from a library of its own
// when the first file of that language is opened.
#pragma once

#include "syntax/kinds.hpp"
#include "syntax/query.hpp"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::syntax {

struct Grammar {
    std::string name;
    const TSLanguage* language = nullptr;
    // Written for people, like Markdown: its signs belong to the sentence, and
    // in a text of another language it only adds to the colour that is there.
    bool is_prose = false;
    Query colours;
    std::vector<std::optional<Paint>> paints; // one per name in `colours`
    Query embedded; // parts in other languages
    Query whole;    // the same for parts that are read together
    std::string symbol_questions;

    // Functions, types, headings. Made when first asked for: in some languages
    // that takes as long as all the rest, and the first colours can do without.
    [[nodiscard]] const Query& symbols() const;

private:
    mutable std::once_flag m_symbols_made;
    mutable Query m_symbols;
};

// Slow the first time, so only from a helper thread. Null when the parser is
// not there or does not fit this app; that is remembered, not tried again.
[[nodiscard]] std::shared_ptr<const Grammar> grammar(const std::string& parser);

} // namespace guoi::syntax
