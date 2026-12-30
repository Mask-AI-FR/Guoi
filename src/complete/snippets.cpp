#include "complete/snippets.hpp"

#include "json/json.hpp"
#include "platform/files.hpp"
#include "platform/tasks.hpp"

#include <utility>

namespace guoi::complete {

namespace {

using Table = std::map<std::string, std::vector<Snippet>>;

Table& table() {
    static Table all;
    return all;
}

Snippet read_one(const json::Value& entry) {
    Snippet out;
    out.word = entry["word"].as_string();
    out.title = entry["title"].as_string();
    out.anywhere = entry["anywhere"].as_bool();
    for (const json::Value& line : entry["body"].items()) {
        if (!out.body.empty()) out.body += "\n";
        out.body += line.as_string();
    }
    return out;
}

} // namespace

Table read_snippets(const std::filesystem::path& file) {
    Table out;
    const auto bytes = platform::read_file(file, 4u << 20);
    const auto data = bytes ? json::parse(*bytes) : std::nullopt;
    if (!data) return out;
    for (const json::Value& group : data->items()) {
        std::vector<Snippet> snippets;
        for (const json::Value& entry : group["snippets"].items()) {
            Snippet snippet = read_one(entry);
            if (!snippet.word.empty() && !snippet.body.empty()) snippets.push_back(std::move(snippet));
        }
        for (const json::Value& language : group["languages"].items()) {
            std::vector<Snippet>& all = out[language.as_string()];
            all.insert(all.end(), snippets.begin(), snippets.end());
        }
    }
    return out;
}

void load_snippets() {
    static bool asked = false;
    if (std::exchange(asked, true)) return;
    platform::in_background([] { return read_snippets(platform::resource_folder() / "languages" / "snippets.json"); },
                            [](Table all) { table() = std::move(all); });
}

const std::vector<Snippet>& snippets_for(const syntax::Language& language) {
    static const std::vector<Snippet> none;
    const auto found = table().find(language.id);
    return found == table().end() ? none : found->second;
}

} // namespace guoi::complete
