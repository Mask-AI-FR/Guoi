#include "window/place_lines.hpp"

#include "platform/tasks.hpp"
#include "window/content.hpp"

#include <map>
#include <utility>
#include <variant>

namespace guoi::window {

namespace {

// Longer lines are made by programs; the start of one says enough.
constexpr std::size_t kLongest = 300;

// Never cuts a letter such as é in two.
std::size_t start_of_sign(const std::string& words, std::size_t at) {
    while (at > 0 && (static_cast<unsigned char>(words[at]) & 0xC0) == 0x80) --at;
    return at;
}

std::vector<NamedPlace> read_lines(const std::vector<lsp::Place>& places, std::map<std::string, text::Text> texts) {
    std::vector<NamedPlace> out;
    for (const lsp::Place& place : places) {
        auto text = texts.find(place.path);
        if (text == texts.end()) {
            const Content content = read_content(place.path);
            const auto* read = std::get_if<TextContent>(&content);
            text = texts.emplace(place.path, read ? read->loaded.text : text::Text()).first;
        }
        const int line = place.range.start.line;
        std::string words = line >= 0 && line < text->second.line_count() ? text->second.line(line) : std::string();
        if (words.size() > kLongest) words.resize(start_of_sign(words, kLongest));
        out.push_back({place, std::move(words)});
    }
    return out;
}

} // namespace

void name_places(const std::vector<lsp::Place>& places, const std::function<std::optional<text::Text>(const std::string& path)>& open_text,
                 std::function<void(std::vector<NamedPlace>)> answer) {
    std::map<std::string, text::Text> texts;
    for (const lsp::Place& place : places) {
        if (texts.contains(place.path)) continue;
        if (auto text = open_text(place.path)) texts.emplace(place.path, std::move(*text));
    }
    platform::in_background([places, texts = std::move(texts)] { return read_lines(places, texts); }, std::move(answer));
}

} // namespace guoi::window
