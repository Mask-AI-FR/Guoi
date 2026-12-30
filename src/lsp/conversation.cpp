#include "lsp/conversation.hpp"

#include "lsp/farewell.hpp"
#include "lsp/wire.hpp"
#include "platform/tasks.hpp"

#include <map>
#include <mutex>
#include <vector>

namespace guoi::lsp {

namespace {

constexpr std::size_t kLastWords = 2000;
constexpr int kNoSuchMethod = -32601;

// Diaries of the server. Nobody reads them here, and they can hold parts of the
// user's files, so they are not even passed on.
bool is_chatter(std::string_view method) { return method == "window/logMessage" || method == "telemetry/event" || method == "$/logTrace"; }

json::Value message(std::string_view method, json::Value params) {
    json::Value out = json::Value::object({{"jsonrpc", "2.0"}, {"method", method}});
    if (!params.is_null()) out.set("params", std::move(params));
    return out;
}

} // namespace

// What the reading thread and the window thread both use. It never owns the
// process: the reading thread belongs to the process and could not end it.
struct Conversation::Shared : std::enable_shared_from_this<Shared> {
    std::mutex mutex; // of `waiting`, `complaints` and `closed`
    std::map<int, Prepare> waiting;
    std::string complaints;
    bool closed = false;

    Unframer unframer; // reading thread only
    Hooks hooks;       // window thread only
    int last_number = 0;
    std::string refusal; // window thread only
    platform::Process* process = nullptr; // window thread only, null once we left

    [[nodiscard]] bool is_closed() {
        const std::lock_guard lock(mutex);
        return closed;
    }

    void wait_for(int number, Prepare prepare) {
        const std::lock_guard lock(mutex);
        waiting.emplace(number, std::move(prepare));
    }

    Prepare take(int number) {
        const std::lock_guard lock(mutex);
        const auto found = waiting.find(number);
        if (found == waiting.end()) return {};
        Prepare out = std::move(found->second);
        waiting.erase(found);
        return out;
    }

    // ── on the reading thread ────────────────────────────────────────────────
    void arrived(std::string_view body) {
        // Broken JSON is dropped: the question it may have answered runs into
        // its time limit, which is the same as no answer.
        std::optional<json::Value> parsed = json::parse(body);
        if (!parsed || !parsed->is_object()) return;
        const auto message = std::make_shared<const json::Value>(std::move(*parsed));
        if (!message->has("method")) return answered(message);
        if (is_chatter((*message)["method"].as_string())) return;
        platform::on_window([self = shared_from_this(), message] { self->spoken_to(message); });
    }

    void answered(const std::shared_ptr<const json::Value>& answer) {
        const Prepare prepare = take(static_cast<int>((*answer)["id"].as_int(-1)));
        if (!prepare) return; // too late, or never asked
        if (!answer->has("error")) return platform::on_window(prepare(Params(answer, &(*answer)["result"])));
        platform::on_window([self = shared_from_this(), use = prepare(nullptr), answer] {
            self->refusal = (*answer)["error"]["message"].as_string();
            use();
            self->refusal.clear();
        });
    }

    // ── on the window thread ─────────────────────────────────────────────────
    void spoken_to(const std::shared_ptr<const json::Value>& said) {
        if (is_closed()) return;
        const std::string& method = (*said)["method"].as_string();
        const Params params(said, &(*said)["params"]);
        if (!said->has("id")) return hooks.told(method, params);
        hooks.asked(method, params, [weak = weak_from_this(), said](std::optional<json::Value> result) {
            if (const auto self = weak.lock()) self->reply(*said, std::move(result));
        });
    }

    void reply(const json::Value& question, std::optional<json::Value> result) const {
        json::Value answer = json::Value::object({{"jsonrpc", "2.0"}, {"id", question["id"]}});
        if (result) answer.set("result", std::move(*result));
        else answer.set("error", json::Value::object({{"code", kNoSuchMethod}, {"message", "method not found: " + question["method"].as_string()}}));
        if (process) process->write(framed(json::dump(answer)));
    }

    // Nobody will answer any more.
    void give_up() {
        std::map<int, Prepare> open;
        {
            const std::lock_guard lock(mutex);
            closed = true;
            open.swap(waiting);
        }
        for (auto& [number, prepare] : open) platform::on_window(prepare(nullptr));
    }
};

std::unique_ptr<Conversation> Conversation::start(const platform::Command& command, Hooks hooks) {
    auto shared = std::make_shared<Shared>();
    shared->hooks = std::move(hooks);
    platform::Process::Listener listener;
    listener.output = [shared](std::string_view bytes) {
        shared->unframer.take(bytes, [&shared](std::string_view body) { shared->arrived(body); });
    };
    listener.errors = [shared](std::string_view bytes) {
        const std::lock_guard lock(shared->mutex);
        shared->complaints += bytes;
        if (shared->complaints.size() > kLastWords) shared->complaints.erase(0, shared->complaints.size() - kLastWords);
    };
    listener.ended = [shared](int) {
        platform::on_window([shared] {
            if (shared->is_closed()) return;
            shared->give_up();
            shared->hooks.ended();
        });
    };
    std::unique_ptr<platform::Process> process = platform::Process::start(command, std::move(listener));
    if (!process) return nullptr;
    std::unique_ptr<Conversation> out(new Conversation);
    out->m_shared = shared;
    out->m_process = std::move(process);
    shared->process = out->m_process.get();
    return out;
}

Conversation::~Conversation() {
    m_shared->process = nullptr;
    m_shared->give_up();
    // Every server ends when told to exit; asking for a shutdown first is the
    // polite form, and its answer does not matter.
    json::Value shutdown = message("shutdown", nullptr);
    shutdown.set("id", ++m_shared->last_number);
    m_process->write(framed(json::dump(shutdown)));
    m_process->write(framed(json::dump(message("exit", nullptr))));
    see_off(std::move(m_process));
}

void Conversation::tell(std::string_view method, json::Value params) { m_process->write(framed(json::dump(message(method, std::move(params))))); }

int Conversation::send(std::string_view method, json::Value params, float seconds, Prepare prepare) {
    const int number = ++m_shared->last_number;
    if (m_shared->is_closed()) { // the server is gone already
        platform::on_window(prepare(nullptr));
        return number;
    }
    json::Value question = message(method, std::move(params));
    question.set("id", number);
    m_shared->wait_for(number, std::move(prepare));
    m_process->write(framed(json::dump(question)));
    platform::after(seconds, [weak = std::weak_ptr(m_shared), number] {
        const auto shared = weak.lock();
        if (const Prepare late = shared ? shared->take(number) : Prepare()) late(nullptr)();
    });
    return number;
}

void Conversation::cancel(int question) {
    const Prepare prepare = m_shared->take(question);
    if (!prepare) return;
    tell("$/cancelRequest", json::Value::object({{"id", question}}));
    platform::on_window(prepare(nullptr));
}

const std::string& Conversation::refusal() const { return m_shared->refusal; }

std::string Conversation::last_words() const {
    const std::lock_guard lock(m_shared->mutex);
    return m_shared->complaints;
}

} // namespace guoi::lsp
