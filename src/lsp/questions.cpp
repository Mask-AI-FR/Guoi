// The questions of the user, put to the server of a file.
#include "complete/words.hpp"
#include "lsp/answers.hpp"
#include "lsp/servers_state.hpp"

#include <map>
#include <string>
#include <utility>

namespace guoi::lsp {

namespace {

using json::Value;
using Params = Conversation::Params;

// Seconds after which the answer is of no use any more.
constexpr float kForACard = 4;
constexpr float kForAPlace = 15;
constexpr float kForAChange = 30;
constexpr float kForFormatting = 5; // saving may wait for it

// Whether a file still has the text that a server answered about. One that was
// closed all the time counts as the same: there is no text here to compare.
bool is_unchanged(const std::map<std::string, text::Text>& before, const std::map<std::string, text::Text>& now, const std::string& path) {
    const auto old = before.find(path);
    const auto current = now.find(path);
    if (old == before.end() || current == now.end()) return old == before.end() && current == now.end();
    return old->second.same_copy(current->second);
}

} // namespace

void Servers::hover(const std::string& path, text::Position at, std::function<void(std::optional<Hover>)> answer) {
    const auto ready = m_impl->ready_for(path);
    if (!ready || !ready->client->abilities().explains) return answer(std::nullopt);
    const auto read = [places = Places(*ready->text, ready->client->abilities().units)](const Params& result) mutable { return read_hover(*result, places); };
    ready->client->ask("textDocument/hover", ready->client->about(path, at), kForACard, read,
                       [answer](std::optional<std::optional<Hover>> hover) { answer(hover ? std::move(*hover) : std::nullopt); });
}

void Servers::signature(const std::string& path, text::Position at, std::function<void(std::optional<Signature>)> answer) {
    const auto ready = m_impl->ready_for(path);
    if (!ready || !ready->client->abilities().arguments) return answer(std::nullopt);
    ready->client->ask("textDocument/signatureHelp", ready->client->about(path, at), kForACard, [](const Params& result) { return read_signature(*result); },
                       [answer](std::optional<std::optional<Signature>> signature) { answer(signature ? std::move(*signature) : std::nullopt); });
}

std::string Servers::argument_signs(const std::string& path) const {
    const auto ready = m_impl->ready_for(path);
    return ready ? ready->client->abilities().argument_signs : std::string();
}

void Servers::definition(const std::string& path, text::Position at, std::function<void(std::vector<Place>)> answer) {
    const auto ready = m_impl->ready_for(path);
    if (!ready || !ready->client->abilities().definition) return answer({});
    const auto read = [library = Library(m_impl->open_texts()), units = ready->client->abilities().units](const Params& result) mutable {
        return read_places(*result, library, units);
    };
    ready->client->ask("textDocument/definition", ready->client->about(path, at), kForAPlace, read,
                       [answer](std::optional<std::vector<Place>> places) { answer(places ? std::move(*places) : std::vector<Place>()); });
}

void Servers::references(const std::string& path, text::Position at, std::function<void(std::vector<Place>)> answer) {
    const auto ready = m_impl->ready_for(path);
    if (!ready || !ready->client->abilities().uses) return answer({});
    Value params = ready->client->about(path, at);
    params.set("context", Value::object({{"includeDeclaration", true}}));
    const auto read = [library = Library(m_impl->open_texts()), units = ready->client->abilities().units](const Params& result) mutable {
        return read_places(*result, library, units);
    };
    ready->client->ask("textDocument/references", std::move(params), kForAPlace, read,
                       [answer](std::optional<std::vector<Place>> places) { answer(places ? std::move(*places) : std::vector<Place>()); });
}

void Servers::name_at(const std::string& path, text::Position at, std::function<void(std::optional<std::string>)> answer) {
    const auto ready = m_impl->ready_for(path);
    if (!ready || !ready->client->abilities().rename) return answer(std::nullopt);
    const text::Text text = *ready->text;
    const std::string_view signs = complete::name_signs(*m_impl->files.at(path).language);
    const std::string name = text.slice(text.offset(complete::name_start(text, at, signs)), text.offset(complete::name_end(text, at, signs)));
    if (!ready->client->abilities().rename_check) return answer(name.empty() ? std::nullopt : std::optional(name));
    const auto read = [text, name, places = Places(text, ready->client->abilities().units)](const Params& result) mutable {
        if (result->has("placeholder")) return (*result)["placeholder"].as_string();
        const Value& range = result->has("range") ? (*result)["range"] : *result;
        if (range.has("start")) {
            const text::Range found = places.read_range(range);
            return text.slice(text.offset(found.start), text.offset(found.end));
        }
        return (*result)["defaultBehavior"].as_bool() ? name : std::string(); // null: it cannot be changed
    };
    ready->client->ask("textDocument/prepareRename", ready->client->about(path, at), kForAPlace, read, [answer](std::optional<std::string> found) {
        answer(found && !found->empty() ? std::move(found) : std::nullopt);
    });
}

void Servers::rename(const std::string& path, text::Position at, const std::string& name,
                     std::function<void(std::vector<FileEdit>, const std::string& problem)> answer) {
    const auto ready = m_impl->ready_for(path);
    if (!ready || !ready->client->abilities().rename) return answer({}, {});
    Value params = ready->client->about(path, at);
    params.set("newName", name);
    const auto read = [library = Library(m_impl->open_texts()), units = ready->client->abilities().units](const Params& result) mutable {
        return read_file_edits(*result, library, units);
    };
    // The places it answers with are those of the texts it knew.
    const auto before = m_impl->open_texts();
    ready->client->ask("textDocument/rename", std::move(params), kForAChange, read,
                       [answer, before, weak = std::weak_ptr(m_impl), client = ready->client](std::optional<std::optional<std::vector<FileEdit>>> edits) {
                           const auto impl = weak.lock();
                           if (!impl) return answer({}, {}); // the folder was closed
                           if (!edits) return answer({}, client->refusal());
                           if (!*edits) return answer({}, "Guoi cannot make this change.");
                           const auto now = impl->open_texts();
                           for (const FileEdit& edit : **edits) {
                               if (!is_unchanged(before, now, edit.path)) return answer({}, "The code changed in the meantime. Try again.");
                           }
                           answer(std::move(**edits), {});
                       });
}

void Servers::format(const std::string& path, int tab_size, bool tabs, std::function<void(std::vector<std::pair<text::Range, std::string>>)> answer) {
    const auto ready = m_impl->ready_for(path);
    if (!ready || !ready->client->abilities().format) return answer({});
    Value params = ready->client->about(path);
    params.set("options", Value::object({{"tabSize", tab_size}, {"insertSpaces", !tabs}}));
    const text::Text text = *ready->text;
    const auto read = [places = Places(text, ready->client->abilities().units)](const Params& result) mutable { return read_edits(*result, places); };
    ready->client->ask("textDocument/formatting", std::move(params), kForFormatting, read, [answer, text, path, client = ready->client](std::optional<Edits> edits) {
        const text::Text* now = client->text_of(path);
        // Somebody typed while it was thinking: these places are not right any more.
        if (!edits || !now || !now->same_copy(text)) return answer({});
        answer(std::move(*edits));
    });
}

} // namespace guoi::lsp
