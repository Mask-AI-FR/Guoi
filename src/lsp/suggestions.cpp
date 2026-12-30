#include "lsp/suggestions.hpp"

#include "lsp/answers.hpp"
#include "lsp/doc_comment.hpp"
#include "lsp/servers_state.hpp"
#include "lsp/short_type.hpp"

#include <algorithm>
#include <array>

namespace guoi::lsp {

namespace {

using complete::Item;
using complete::ItemKind;
using json::Value;
using Params = Conversation::Params;

constexpr float kForSuggestions = 6;
constexpr float kForDetails = 4;
constexpr std::size_t kMostSuggestions = 20000; // whole libraries come at once from some servers

ItemKind kind_of(std::int64_t kind) {
    using enum ItemKind;
    // The numbers of the standard: 1 is text, 25 a type parameter.
    static constexpr std::array<ItemKind, 26> kKinds = {other, word, method, function, function, property, variable, type, type, module, property, constant, constant,
                                                        type,  keyword, snippet, constant, file, other, file, constant, constant, type, property, keyword, type};
    return kind >= 0 && kind < static_cast<std::int64_t>(kKinds.size()) ? kKinds[static_cast<std::size_t>(kind)] : other;
}

// clangd puts a space or a dot before a name, for a column we do not have.
std::string trimmed(std::string_view label) {
    while (label.starts_with(' ') || label.starts_with("•")) label.remove_prefix(label.starts_with(' ') ? 1 : std::string_view("•").size());
    return std::string(label);
}

// On the right stands where it comes from, or its type.
void read_type(const Value& entry, Item& item) {
    const std::string& place = entry["labelDetails"]["description"].as_string();
    const std::string& arguments = entry["labelDetails"]["detail"].as_string();
    const std::string& said = entry["detail"].as_string();
    if (std::string type = type_in(place.empty() ? said : place, item.label); !type.empty()) item.detail = std::move(type);
    if (!said.empty()) item.signature = in_one_line(said);
    // clangd tells the arguments apart from what comes back.
    const bool is_call = item.kind == ItemKind::function || item.kind == ItemKind::method;
    if (is_call && arguments.starts_with('(') && said.find('(') == std::string::npos) item.signature = in_one_line(item.label + arguments);
    if (!item.signature.empty()) return;
    // Pyright tells it only in front of the help text.
    const std::string code = first_code(item.about);
    item.signature = in_one_line(code);
    if (item.detail.empty()) item.detail = type_in(code, item.label);
}

struct Defaults {
    const Value& range;
    bool snippets = false;
};

void read_words(const Value& entry, const Defaults& defaults, Places& places, Item& item) {
    const Value& edit = entry["textEdit"];
    const Value& range = edit.is_object() ? edit[edit.has("insert") ? "insert" : "range"] : defaults.range[defaults.range.has("insert") ? "insert" : "range"];
    const Value& own_range = range.is_null() ? defaults.range : range;
    if (own_range.is_object() && own_range.has("start")) item.replaces = places.read_range(own_range);
    if (edit.is_object()) item.insert = edit["newText"].as_string();
    else if (entry["textEditText"].is_string()) item.insert = entry["textEditText"].as_string();
    else item.insert = entry["insertText"].as_string();
    if (item.insert.empty() && !edit.is_object()) item.insert = entry["label"].as_string();
    item.snippet = entry.has("insertTextFormat") ? entry["insertTextFormat"].as_int() == 2 : defaults.snippets;
}

bool is_outdated(const Value& entry) {
    const json::Array& tags = entry["tags"].items();
    return entry["deprecated"].as_bool() || std::any_of(tags.begin(), tags.end(), [](const Value& tag) { return tag.as_int() == 1; });
}

} // namespace

complete::Answer read_suggestions(const Conversation::Params& result, Places& places, const syntax::Language& language) {
    complete::Answer out;
    const Value& list = result->is_array() ? *result : (*result)["items"];
    const Value& defaults_given = (*result)["itemDefaults"];
    const Defaults defaults{defaults_given["editRange"], defaults_given["insertTextFormat"].as_int() == 2};
    out.partial = (*result)["isIncomplete"].as_bool();
    out.items.reserve(std::min(list.items().size(), kMostSuggestions));
    for (const Value& entry : list.items()) {
        if (out.items.size() == kMostSuggestions) break;
        Item item;
        item.label = trimmed(entry["label"].as_string());
        if (item.label.empty()) continue;
        item.about = readable_comment(read_markdown(entry["documentation"]), language);
        item.kind = kind_of(entry["kind"].as_int());
        read_type(entry, item);
        item.filter = trimmed(entry["filterText"].as_string());
        item.order = entry["sortText"].as_string();
        item.preferred = entry["preselect"].as_bool();
        item.outdated = is_outdated(entry);
        item.again = entry["command"]["command"].as_string() == "editor.action.triggerSuggest";
        read_words(entry, defaults, places, item);
        item.also = read_edits(entry["additionalTextEdits"], places);
        item.origin = std::shared_ptr<const void>(result, &entry);
        out.items.push_back(std::move(item));
    }
    return out;
}

complete::Item with_details(complete::Item item, const json::Value& result, Places& places, const syntax::Language& language) {
    if (std::string about = read_markdown(result["documentation"]); !about.empty()) item.about = readable_comment(std::move(about), language);
    read_type(result, item);
    if (Edits also = read_edits(result["additionalTextEdits"], places); !also.empty()) item.also = std::move(also);
    return item;
}

namespace {

// The servers' part of the list, for all files of one window.
class Suggestions final : public complete::Source {
public:
    explicit Suggestions(std::weak_ptr<Servers::Impl> servers) : m_servers(std::move(servers)) {}

    void ask(const complete::Question& question, std::function<void(complete::Answer)> answer) override {
        const auto servers = m_servers.lock();
        const auto ready = servers ? servers->ready_for(question.path) : std::nullopt;
        if (!ready || !ready->client->abilities().suggestions) return answer({});
        if (const auto before = m_client.lock()) before->cancel(m_question); // nobody waits for it now
        Value params = ready->client->about(question.path, question.at);
        params.set("context", question.trigger ? Value::object({{"triggerKind", 2}, {"triggerCharacter", std::string(1, question.trigger)}}) : Value::object({{"triggerKind", 1}}));
        const auto read = [places = Places(*ready->text, ready->client->abilities().units), language = question.language](const Params& result) mutable {
            return read_suggestions(result, places, *language);
        };
        m_client = ready->client;
        m_language = question.language;
        m_path = question.path;
        m_question = ready->client->ask("textDocument/completion", std::move(params), kForSuggestions, read, [answer](std::optional<complete::Answer> found) {
            answer(found ? std::move(*found) : complete::Answer());
        });
    }

    void complete_item(const complete::Item& item, std::function<void(complete::Item)> answer) override {
        const auto client = m_client.lock();
        const text::Text* text = client ? client->text_of(m_path) : nullptr;
        if (!text || !item.origin || !client->abilities().more_about_suggestions) return answer(item);
        const auto read = [item, places = Places(*text, client->abilities().units), language = m_language](const Params& result) mutable {
            return with_details(std::move(item), *result, places, *language);
        };
        client->ask("completionItem/resolve", *static_cast<const Value*>(item.origin.get()), kForDetails, read,
                    [answer, item](std::optional<complete::Item> full) { answer(full ? std::move(*full) : item); });
    }

    [[nodiscard]] std::string triggers(const syntax::Language& language) const override {
        const auto servers = m_servers.lock();
        const Servers::Impl::Slot* slot = servers ? servers->slot_for(language) : nullptr;
        return slot && slot->client ? slot->client->abilities().suggestion_signs : std::string();
    }

private:
    std::weak_ptr<Servers::Impl> m_servers;
    std::weak_ptr<Client> m_client; // that was asked last...
    std::string m_path;             // ...about this file...
    const syntax::Language* m_language = nullptr; // ...in this language
    int m_question = 0;
};

} // namespace

std::shared_ptr<complete::Source> Servers::suggestions() { return std::make_shared<Suggestions>(m_impl); }

} // namespace guoi::lsp
