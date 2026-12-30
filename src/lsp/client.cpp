#include "lsp/client.hpp"

#include "lsp/uri.hpp"
#include "platform/files.hpp"
#include "platform/tasks.hpp"

#include <unistd.h>

#include <algorithm>
#include <filesystem>

namespace guoi::lsp {

namespace {

using json::Value;

constexpr float kToIntroduce = 60;   // a server may read a lot before it says hello
constexpr int kMostRestarts = 3;
constexpr float kRestartPause = 1;   // times the number of stops
constexpr float kHealthy = 300;      // a server that worked this long starts with a clean record
constexpr float kChangePause = 0.15f; // progress comes many times a second
constexpr float kTextPause = 0.3f;
constexpr int kStepBack = 5; // reading a whole project must not slow down typing

// Servers read every open text again at each change. In a text this big that
// would keep the computer busy without end.
constexpr std::size_t kLargestText = 4u << 20;

std::string last_line(const std::string& words) {
    std::string out;
    std::size_t end = words.find_last_not_of(" \n\r\t");
    if (end == std::string::npos) return out;
    const std::size_t start = words.find_last_of('\n', end);
    out = words.substr(start == std::string::npos ? 0 : start + 1, end - (start == std::string::npos ? 0 : start + 1) + 1);
    if (out.size() > 200) out.resize(200);
    return out;
}

} // namespace

Client::Client(Setup setup, Hooks hooks) : m_setup(std::move(setup)), m_hooks(std::move(hooks)) {
    if (!m_setup.folder.empty()) m_projects.push_back({m_setup.folder, m_setup.settings});
}

std::string Client::detail() const {
    if (m_state == State::failed) return m_reason;
    if (m_progress.empty()) return {};
    const Progress& newest = m_progress.rbegin()->second;
    std::string out = newest.title;
    if (!newest.message.empty()) out += (out.empty() ? "" : ": ") + newest.message;
    if (newest.percent >= 0) out += " " + std::to_string(newest.percent) + " %";
    return out;
}

std::optional<Client::Work> Client::long_work() const {
    const auto found = std::find_if(m_progress.rbegin(), m_progress.rend(), [](const auto& entry) { return entry.second.lasts; });
    return found == m_progress.rend() ? std::nullopt : std::optional(Work{found->second.percent});
}

// ── its life ────────────────────────────────────────────────────────────────

void Client::start() {
    m_state = State::starting;
    m_complaint.clear();
    m_unwell.clear();
    m_abilities = {};
    platform::Command command;
    command.words = m_setup.launch.words;
    command.environment = {kNoReports};
    // Without a project it still must not start in a folder full of other things.
    command.folder = m_setup.folder.empty() ? "/" : m_setup.folder;
    command.nice = kStepBack;
    m_conversation = Conversation::start(command, conversation_hooks());
    tell_changed();
    if (!m_conversation) return ended();
    m_known_projects = m_projects.size();
    m_conversation->ask("initialize", introduction(), kToIntroduce, [](const Conversation::Params& answer) { return read_abilities(*answer); }, [weak = weak_from_this()](std::optional<Abilities> abilities) {
        const auto self = weak.lock();
        // Gone, started again, or stopped: ended() takes care of the last one.
        if (!self || self->m_state != State::starting || !self->m_conversation) return;
        if (abilities) self->begin(*abilities);
        else self->ended();
    });
}

Conversation::Hooks Client::conversation_hooks() {
    const auto weak = weak_from_this();
    Conversation::Hooks out;
    out.told = [weak](const std::string& method, const Conversation::Params& params) {
        if (const auto self = weak.lock()) self->told(method, params);
    };
    out.asked = [weak](const std::string& method, const Conversation::Params& params, const Conversation::Reply& reply) {
        if (const auto self = weak.lock()) self->asked(method, params, reply);
    };
    out.ended = [weak] {
        if (const auto self = weak.lock()) self->ended();
    };
    return out;
}

json::Value Client::introduction() const {
    Value out = Value::object({{"processId", static_cast<std::int64_t>(::getpid())},
                               {"clientInfo", Value::object({{"name", "Guoi"}})},
                               {"locale", "en"},
                               {"rootPath", m_setup.folder.empty() ? Value() : Value(m_setup.folder)},
                               {"rootUri", m_setup.folder.empty() ? Value() : Value(uri_of(m_setup.folder))},
                               {"workspaceFolders", folders()},
                               {"capabilities", our_abilities()},
                               {"trace", "off"}});
    if (!m_setup.options.is_null()) out.set("initializationOptions", m_setup.options);
    return out;
}

void Client::begin(const Abilities& abilities) {
    m_abilities = abilities;
    m_state = State::ready;
    m_conversation->tell("initialized", Value(json::Object{}));
    if (!m_setup.settings.is_null()) m_conversation->tell("workspace/didChangeConfiguration", Value::object({{"settings", m_setup.settings}}));
    tell_new_folders(); // some came while it introduced itself
    for (const auto& [path, file] : m_files) m_conversation->tell("textDocument/didOpen", file.opening());
    ask_for_problems_soon({}, true);
    platform::after(kHealthy, [weak = weak_from_this(), conversation = m_conversation.get()] {
        const auto self = weak.lock();
        if (self && self->m_conversation.get() == conversation) self->m_stops = 0;
    });
    tell_changed();
}

// The server is not there any more, or never was.
void Client::ended() {
    const std::string words = m_conversation ? last_line(m_conversation->last_words()) : std::string();
    m_conversation.reset();
    m_abilities = {};
    m_progress.clear();
    m_watched = {};
    forget_problems();
    if (++m_stops > kMostRestarts) {
        m_state = State::failed;
        m_reason = m_setup.name + " stopped " + std::to_string(m_stops) + " times." + (words.empty() ? "" : " It said: " + words);
        return tell_changed();
    }
    m_state = State::starting;
    tell_changed();
    platform::after(kRestartPause * static_cast<float>(m_stops), [weak = weak_from_this()] {
        const auto self = weak.lock();
        if (self && !self->m_conversation && self->m_state == State::starting) self->start();
    });
}

void Client::tell_changed() {
    if (std::exchange(m_change_waits, true)) return;
    platform::after(kChangePause, [weak = weak_from_this()] {
        const auto self = weak.lock();
        if (!self) return;
        self->m_change_waits = false;
        self->m_hooks.changed();
    });
}

// ── the open files ──────────────────────────────────────────────────────────

void Client::open(const std::string& path, const std::string& language, const text::Text& text) {
    if (text.size() > kLargestText) return;
    const auto [file, added] = m_files.insert_or_assign(path, KnownFile(path, language, text));
    if (m_state != State::ready) return;
    if (!added) m_conversation->tell("textDocument/didClose", about(path));
    m_conversation->tell("textDocument/didOpen", file->second.opening());
    ask_for_problems_soon(path, false);
}

void Client::change(const std::string& path, const text::Text& now, const std::vector<text::Change>& changes) {
    const auto file = m_files.find(path);
    if (file == m_files.end()) return;
    if (now.size() > kLargestText) return close(path); // it grew too big
    const std::optional<Value> message = file->second.change(now, changes, m_abilities);
    if (m_state != State::ready) return; // it is opened with its newest text later
    if (message) m_conversation->tell("textDocument/didChange", *message);
    else send_text_soon();
    ask_for_problems_soon(path, false);
}

// Problems should come without a question too.
void Client::send_text_soon() {
    if (std::exchange(m_text_waits, true)) return;
    platform::after(kTextPause, [weak = weak_from_this()] {
        const auto self = weak.lock();
        if (!self) return;
        self->m_text_waits = false;
        if (self->m_state == State::ready) self->send_waiting_texts();
    });
}

void Client::send_waiting_texts() {
    for (auto& [path, file] : m_files) {
        if (const std::optional<Value> message = file.waiting()) m_conversation->tell("textDocument/didChange", *message);
    }
}

void Client::save(const std::string& path) {
    const auto file = m_files.find(path);
    if (file == m_files.end() || m_state != State::ready || !m_abilities.save) return;
    send_waiting_texts();
    Value params = about(path);
    if (m_abilities.save_with_text) params.set("text", file->second.text().str());
    m_conversation->tell("textDocument/didSave", std::move(params));
    ask_for_problems_soon(path, false);
}

void Client::close(const std::string& path) {
    if (m_files.erase(path) == 0 || m_state != State::ready) return;
    m_conversation->tell("textDocument/didClose", about(path));
    const auto problems = m_problems.find(path);
    if (problems == m_problems.end() || problems->second.asked.empty()) return;
    problems->second.asked.clear(); // nobody asks about it any more
    show_problems(path);
}

void Client::files_changed(const std::vector<std::string>& paths) {
    if (m_state != State::ready || m_watched.empty()) return;
    std::vector<std::string> wanted;
    std::copy_if(paths.begin(), paths.end(), std::back_inserter(wanted), [this](const std::string& path) { return m_watched.wants(path); });
    if (wanted.empty()) return;
    const auto look = [wanted] {
        constexpr int kChanged = 2;
        constexpr int kDeleted = 3;
        Value out(json::Array{});
        for (const std::string& path : wanted) out.push(Value::object({{"uri", uri_of(path)}, {"type", platform::stamp(path) == 0 ? kDeleted : kChanged}}));
        return out;
    };
    platform::in_background(look, [weak = weak_from_this()](Value changes) {
        const auto self = weak.lock();
        if (!self || self->m_state != State::ready) return;
        self->m_conversation->tell("workspace/didChangeWatchedFiles", Value::object({{"changes", std::move(changes)}}));
        self->ask_for_problems_soon({}, true);
    });
}

const text::Text* Client::text_of(const std::string& path) const {
    const auto file = m_files.find(path);
    return file == m_files.end() ? nullptr : &file->second.text();
}

json::Value Client::about(const std::string& path) const { return Value::object({{"textDocument", Value::object({{"uri", uri_of(path)}})}}); }

json::Value Client::about(const std::string& path, text::Position at) const {
    Value out = about(path);
    if (const text::Text* text = text_of(path)) out.set("position", Places(*text, m_abilities.units).write(at));
    return out;
}

std::string Client::refusal() const { return m_conversation ? m_conversation->refusal() : std::string(); }

void Client::cancel(int question) {
    if (m_conversation && question > 0) m_conversation->cancel(question);
}

} // namespace guoi::lsp
