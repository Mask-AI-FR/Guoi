#include "syntax/kinds.hpp"

#include <algorithm>
#include <array>

namespace guoi::syntax {

namespace {

struct Entry {
    std::string_view name;
    std::optional<Paint> paint;
};

constexpr std::optional<Paint> kNoColour;

// Sorted by name. Several generations of names are in use, so many say the same.
constexpr auto kEntries = std::to_array<Entry>({
    {"_", kNoColour},
    {"annotation", Paint{Kind::decorator}},
    {"attribute", Paint{Kind::decorator}},
    {"boolean", Paint{Kind::constant}},
    {"character", Paint{Kind::string}},
    {"charset", Paint{Kind::keyword}},
    {"class", Paint{Kind::type}},
    {"comment", Paint{Kind::comment}},
    {"comment.whole", Paint{.kind = Kind::comment, .covers = true}},
    {"conceal", kNoColour},
    {"conditional", Paint{Kind::keyword}},
    {"constant", Paint{Kind::constant}},
    {"constant.numeric", Paint{Kind::number}},
    {"constructor", Paint{Kind::type}},
    {"debug", Paint{Kind::keyword}},
    {"decorator", Paint{Kind::decorator}},
    {"define", Paint{Kind::keyword}},
    {"definition", kNoColour},
    {"delimiter", Paint{Kind::punctuation}},
    {"diff.delta", Paint{Kind::constant}},
    {"diff.minus", Paint{Kind::removed}},
    {"diff.plus", Paint{Kind::added}},
    {"doc", kNoColour},
    {"embedded", Paint{Kind::plain}},
    {"enum", Paint{Kind::type}},
    {"error", kNoColour},
    {"escape", Paint{Kind::string}},
    {"exception", Paint{Kind::keyword}},
    {"field", Paint{Kind::property}},
    {"float", Paint{Kind::number}},
    {"fold", kNoColour},
    {"function", Paint{Kind::function}},
    {"ignore", Paint{.kind = Kind::plain, .gives_way = true}},
    {"import", Paint{Kind::keyword}},
    {"include", Paint{Kind::keyword}},
    {"injection", kNoColour},
    {"interface", Paint{Kind::type}},
    {"keyword", Paint{Kind::keyword}},
    {"label", Paint{Kind::variable}},
    {"local", kNoColour},
    {"macro", Paint{Kind::function}},
    {"markup.bold", Paint{Kind::strong}},
    {"markup.deleted", Paint{Kind::removed}},
    {"markup.heading", Paint{Kind::heading}},
    {"markup.inserted", Paint{Kind::added}},
    {"markup.italic", Paint{Kind::emphasis}},
    {"markup.link", Paint{Kind::link}},
    {"markup.list", Paint{Kind::punctuation}},
    {"markup.math", Paint{Kind::number}},
    {"markup.quote", Paint{Kind::comment}},
    {"markup.raw", Paint{Kind::string}},
    {"markup.strikethrough", Paint{Kind::comment}},
    {"markup.strong", Paint{Kind::strong}},
    {"markup.underline", Paint{Kind::plain}},
    {"media", Paint{Kind::keyword}},
    {"method", Paint{Kind::function}},
    {"module", Paint{Kind::variable}},
    {"name", kNoColour},
    {"namespace", Paint{Kind::variable}},
    {"none", Paint{Kind::plain}},
    {"nospell", kNoColour},
    {"null", Paint{Kind::constant}},
    {"number", Paint{Kind::number}},
    {"operator", Paint{Kind::plain, true}},
    {"parameter", Paint{Kind::parameter}},
    {"preproc", Paint{Kind::keyword}},
    {"property", Paint{Kind::property}},
    {"punctuation", Paint{Kind::punctuation}},
    {"punctuation.weak", Paint{.kind = Kind::punctuation, .gives_way = true}},
    {"reference", kNoColour},
    {"regexp", Paint{Kind::string}},
    {"repeat", Paint{Kind::keyword}},
    {"spell", kNoColour},
    {"storage", Paint{Kind::keyword}},
    {"storageclass", Paint{Kind::keyword}},
    {"string", Paint{Kind::string}},
    {"string.special.key", Paint{Kind::property}},
    {"string.special.symbol", Paint{Kind::constant}},
    {"string.special.url", Paint{Kind::link}},
    {"structure", Paint{Kind::keyword}},
    {"symbol", Paint{Kind::constant}},
    {"tag", Paint{Kind::tag}},
    {"tag.attribute", Paint{Kind::attribute}},
    {"tag.delimiter", Paint{Kind::punctuation}},
    {"text", Paint{Kind::plain}},
    {"text.danger", Paint{Kind::comment}},
    {"text.diff.add", Paint{Kind::added}},
    {"text.diff.delete", Paint{Kind::removed}},
    {"text.emphasis", Paint{Kind::emphasis}},
    {"text.literal", Paint{Kind::string}},
    {"text.math", Paint{Kind::number}},
    {"text.note", Paint{Kind::comment}},
    {"text.quote", Paint{Kind::comment}},
    {"text.reference", Paint{Kind::link}},
    {"text.strike", Paint{Kind::comment}},
    {"text.strong", Paint{Kind::strong}},
    {"text.title", Paint{Kind::heading}},
    {"text.todo", Paint{Kind::comment}},
    {"text.uri", Paint{Kind::link}},
    {"text.warning", Paint{Kind::comment}},
    {"type", Paint{Kind::type}},
    {"type.qualifier", Paint{Kind::keyword}},
    {"url", Paint{Kind::link}},
    {"variable", Paint{Kind::variable}},
    {"variable.member", Paint{Kind::property}},
    {"variable.parameter", Paint{Kind::parameter}},
});

static_assert(std::ranges::is_sorted(kEntries, {}, &Entry::name));

} // namespace

std::optional<Paint> paint_for(std::string_view name) {
    if (name.starts_with('_')) return std::nullopt;
    while (true) {
        const auto found = std::ranges::lower_bound(kEntries, name, {}, &Entry::name);
        if (found != kEntries.end() && found->name == name) return found->paint;
        const std::size_t dot = name.rfind('.');
        if (dot == std::string_view::npos) return std::nullopt;
        name = name.substr(0, dot);
    }
}

} // namespace guoi::syntax
