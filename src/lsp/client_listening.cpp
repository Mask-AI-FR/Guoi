// What a server says and asks by itself.
#include "lsp/client.hpp"

#include "lsp/answers.hpp"
#include "lsp/uri.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <filesystem>

namespace guoi::lsp {

namespace {

using json::Value;

constexpr int kErrorMessage = 1;
constexpr std::size_t kLongestLine = 200;
constexpr std::size_t kLongestAdvice = 600;
constexpr float kLong = 3; // seconds until somebody would wonder

// "python.analysis" in {"python": {"analysis": ...}}.
const Value& at_path(const Value& settings, std::string_view path) {
    const Value* out = &settings;
    while (!path.empty()) {
        const std::size_t dot = std::min(path.find('.'), path.size());
        out = &(*out)[path.substr(0, dot)];
        path.remove_prefix(std::min(dot + 1, path.size()));
    }
    return *out;
}

std::string token_of(const Value& token) { return token.is_string() ? token.as_string() : std::to_string(token.as_int()); }

std::string one_line(const std::string& words) { return shortened(words.substr(0, words.find('\n')), kLongestLine); }

} // namespace

void Client::told(const std::string& method, const Conversation::Params& params) {
    if (method == "textDocument/publishDiagnostics") return take_problems(params);
    if (method == "$/progress") return take_progress(*params);
    if (method == "experimental/serverStatus") return take_health(*params);
    if (method == "window/showMessage" && (*params)["type"].as_int() == kErrorMessage) {
        m_complaint = one_line((*params)["message"].as_string());
        tell_changed();
    }
    // Everything else is optional by the standard, so it is passed over.
}

// rust-analyzer's own way to say that a part of Rust is missing, and how to get
// it. Its help is full of holes until then, which nobody could explain.
void Client::take_health(const json::Value& params) {
    std::string words;
    if (params["health"].as_string() != "ok") words = shortened(params["message"].as_string(), kLongestAdvice);
    if (words == m_unwell) return;
    m_unwell = std::move(words);
    tell_changed();
}

void Client::take_progress(const json::Value& params) {
    const Value& value = params["value"];
    const std::string& kind = value["kind"].as_string();
    const std::string token = token_of(params["token"]);
    if (kind == "end") {
        m_progress.erase(token);
    } else if (kind == "begin" || kind == "report") {
        if (kind == "report" && !m_progress.contains(token)) return;
        if (kind == "begin") begin_progress(token);
        Progress& progress = m_progress[token];
        if (value.has("title")) progress.title = one_line(value["title"].as_string());
        if (value.has("message")) progress.message = one_line(value["message"].as_string());
        if (value.has("percentage")) progress.percent = static_cast<int>(std::clamp<std::int64_t>(value["percentage"].as_int(), 0, 100));
    }
    tell_changed();
}

void Client::begin_progress(const std::string& token) {
    m_progress[token] = {.title = {}, .message = {}, .number = ++m_progress_number};
    platform::after(kLong, [weak = weak_from_this(), token, number = m_progress_number] {
        const auto self = weak.lock();
        if (!self) return;
        const auto found = self->m_progress.find(token);
        if (found == self->m_progress.end() || found->second.number != number) return;
        found->second.lasts = true;
        self->tell_changed();
    });
}

// More branches than usual: one line for each question of the standard that a
// server may ask, and nothing else.
void Client::asked(const std::string& method, const Conversation::Params& params, const Conversation::Reply& reply) {
    if (method == "workspace/configuration") return reply(configuration(*params));
    if (method == "workspace/workspaceFolders") return reply(folders());
    if (method == "workspace/applyEdit") return apply(params, reply);
    if (method == "client/registerCapability") {
        watch((*params)["registrations"]);
        return reply(Value());
    }
    if (method == "client/unregisterCapability") {
        // The spelling mistake is part of the standard.
        for (const Value& entry : (*params)["unregisterations"].items()) m_watched.remove(entry["id"].as_string());
        return reply(Value());
    }
    if (method == "window/showDocument") return reply(Value::object({{"success", false}}));
    if (method == "workspace/diagnostic/refresh") ask_for_problems_soon({}, true);
    // A question with buttons, or "please ask me again": no choice, and yes.
    if (method == "window/showMessageRequest" || method == "window/workDoneProgress/create" || method.ends_with("/refresh")) return reply(Value());
    reply(std::nullopt);
}

void Client::watch(const json::Value& registrations) {
    for (const Value& entry : registrations.items()) {
        if (entry["method"].as_string() == "workspace/didChangeWatchedFiles") m_watched.add(entry["id"].as_string(), entry["registerOptions"]);
    }
}

void Client::apply(const Conversation::Params& params, const Conversation::Reply& reply) {
    const auto read = [params, units = m_abilities.units, texts = m_hooks.open_texts()] {
        Library library(texts);
        return read_file_edits((*params)["edit"], library, units);
    };
    platform::in_background(read, [weak = weak_from_this(), reply](std::optional<std::vector<FileEdit>> edits) {
        const auto self = weak.lock();
        // Only inside the projects: a server has no business elsewhere.
        const auto inside = [&self](const FileEdit& edit) { return self->project_of(edit.path) != nullptr; };
        const bool done = self && edits && std::all_of(edits->begin(), edits->end(), inside) && self->m_hooks.apply(*edits);
        reply(Value::object({{"applied", done}}));
    });
}

json::Value Client::configuration(const json::Value& params) const {
    Value out(json::Array{});
    for (const Value& item : params["items"].items()) {
        // It asks for each project by itself, or for none: then it means the
        // one it was started for.
        const Project* project = project_of(path_of(item["scopeUri"].as_string()));
        out.push(at_path(project ? project->settings : m_setup.settings, item["section"].as_string()));
    }
    return out;
}

} // namespace guoi::lsp
