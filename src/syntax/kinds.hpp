// From the names parsers give to pieces of code ("function.method.call") to
// the few kinds Guoi has colours for. The only place that knows both.
#pragma once

#include "syntax/syntax.hpp"

#include <optional>
#include <string_view>

namespace guoi::syntax {

// How a piece with a certain name is painted.
struct Paint {
    Kind kind = Kind::plain;
    // Some parsers call both "+" and "and" an operator: only the word stands out.
    bool words_are_keywords = false;
    // Only where nothing around it has a colour: the point in "@app.route" is
    // as red as the rest, the one in "self.price" is as quiet as a comma.
    bool gives_way = false;
    // Over everything inside: code behind "/-" or "#_" is a comment as a whole.
    bool covers = false;
};

// Nothing for names that say something else than a colour.
[[nodiscard]] std::optional<Paint> paint_for(std::string_view name);

// True for names of things, which look like the text around them.
[[nodiscard]] constexpr bool looks_plain(Kind kind) {
    return kind == Kind::plain || kind == Kind::variable || kind == Kind::property || kind == Kind::parameter;
}

} // namespace guoi::syntax
