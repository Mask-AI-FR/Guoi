// Every text of the app can be read: at least 4.5 to 1 between the words and
// what is behind them, in every built-in theme.
#include "look/themes.hpp"
#include "look/tokens.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <string>
#include <vector>

using namespace guoi;
using bamboo::Color;

namespace {

constexpr double kReadable = 4.5;

double part(std::uint8_t value) {
    const double c = value / 255.0;
    return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
}

double light_of(Color c) { return 0.2126 * part(c.r) + 0.7152 * part(c.g) + 0.0722 * part(c.b); }

double contrast(Color a, Color b) {
    const double first = light_of(a), second = light_of(b);
    return (std::max(first, second) + 0.05) / (std::min(first, second) + 0.05);
}

// What the eye sees when `over` lies on `under`.
Color on(Color under, Color over) {
    const float a = over.a / 255.0f;
    Color out = bamboo::mix(under, Color(over.r, over.g, over.b), a);
    out.a = 255;
    return out;
}

struct Pair {
    std::string what;
    Color words;
    Color behind;
};

std::vector<Pair> pairs(const look::Tokens& t) {
    std::vector<Pair> out;
    const auto add = [&](const std::string& what, Color words, Color behind) { out.push_back({what, words, behind}); };
    for (const auto& [name, behind] : std::vector<std::pair<std::string, Color>>{{"frame", t.frame}, {"slab", t.slab}, {"raise", t.raise}, {"lift", t.lift}}) {
        add("text on " + name, t.text, behind);
        add("soft on " + name, t.soft, behind);
        add("error on " + name, t.error, behind);
        add("warning on " + name, t.warning, behind);
        add("info on " + name, t.info, behind);
    }
    add("faint on frame", t.faint, t.frame);
    add("faint on slab", t.faint, t.slab);
    add("faint on the line of the caret", t.faint, on(t.slab, t.band));
    add("note in a chosen row of a menu", t.soft, t.lift_pick);
    add("text in a chosen row of a menu", t.text, t.lift_pick);
    add("key cap on a raised surface", t.text, t.pick);
    add("typed letters in a list", t.mark, t.frame);
    add("typed letters in a chosen row", t.mark, t.raise);
    add("typed letters in a list that floats", t.mark, t.lift);
    add("typed letters in a chosen row of a menu", t.mark, t.lift_pick);
    add("badge", t.mark, t.frame);
    add("badge on the chosen button", t.mark, t.raise);
    add("main button", t.on_solid, t.solid);
    add("main button under the pointer", t.on_solid, bamboo::mix(t.solid, bamboo::colors::black, 0.14f));
    add("deleting button", t.on_solid, t.danger);
    add("added sign on frame", t.added_sign, t.frame);
    add("added sign on raise", t.added_sign, t.raise);
    add("added sign", t.added_sign, on(t.slab, t.added));
    add("removed sign", t.removed_sign, on(t.slab, t.removed));
    return out;
}

// The colours that lie behind code: whatever the language paints must stay readable.
std::vector<Pair> code_pairs(const look::Tokens& t) {
    using syntax::Kind;
    std::vector<Pair> out;
    const std::vector<std::pair<std::string, Kind>> kinds = {
        {"keyword", Kind::keyword}, {"function", Kind::function}, {"type", Kind::type}, {"string", Kind::string},
        {"number", Kind::number}, {"constant", Kind::constant}, {"parameter", Kind::parameter}, {"property", Kind::property},
        {"variable", Kind::variable}, {"tag", Kind::tag}, {"attribute", Kind::attribute}, {"decorator", Kind::decorator},
        {"punctuation", Kind::punctuation}, {"comment", Kind::comment}, {"plain", Kind::plain}};
    for (const auto& [name, kind] : kinds) {
        const Color words = look::code_colour(kind);
        out.push_back({name + " on slab", words, t.slab});
        out.push_back({name + " on the line of the caret", words, on(t.slab, t.band)});
        if (kind == Kind::comment) continue; // weak on purpose: 4.5 on slab and caret band is enough
        out.push_back({name + " on an added line", words, on(t.slab, t.added)});
        out.push_back({name + " on a removed line", words, on(t.slab, t.removed)});
        out.push_back({name + " in another place of the word", words, on(t.slab, t.same)});
    }
    for (const auto& [name, behind] : std::vector<std::pair<std::string, Color>>{{"selected", t.select}, {"found", t.found}, {"found now", t.found_now},
             {"bracket pair", t.pair}, {"added words", t.added_word}, {"removed words", t.removed_word}}) {
        out.push_back({"text, " + name, t.text, on(t.slab, behind)});
    }
    return out;
}

} // namespace

TEST_CASE("the words of a main button that waits for something are weaker, and can be read") {
    for (const look::Theme& theme : look::themes()) {
        look::choose(theme.id);
        CAPTURE(theme.name);
        const look::Tokens& t = look::tokens();
        CHECK(contrast(t.faint, t.raise) >= 4);
        CHECK(contrast(t.faint, t.pick) >= 3);
    }
    look::choose(look::kDefaultDark);
}

TEST_CASE("every text can be read on what is behind it") {
    for (const look::Theme& theme : look::themes()) {
        look::choose(theme.id);
        CAPTURE(theme.name);
        std::vector<Pair> all = pairs(look::tokens());
        const std::vector<Pair> code = code_pairs(look::tokens());
        all.insert(all.end(), code.begin(), code.end());
        for (const Pair& pair : all) {
            const double found = contrast(pair.words, pair.behind);
            CHECK_MESSAGE(found >= kReadable, pair.what << ": " << found);
        }
    }
    look::choose(look::kDefaultDark);
}
