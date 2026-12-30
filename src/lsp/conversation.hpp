// One conversation with one running server (JSON-RPC 2.0): questions with a
// time limit, their answers in any order, and what the server says or asks by
// itself. Messages are read on another thread, so a big answer never holds up
// the window.
#pragma once

#include "json/json.hpp"
#include "platform/process.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace guoi::lsp {

class Conversation {
public:
    // Kept as long as somebody holds it, so a big list can go to another thread.
    using Params = std::shared_ptr<const json::Value>;
    // The answer, or nothing when the question makes no sense to us. Once, now
    // or later, on the window thread.
    using Reply = std::function<void(std::optional<json::Value>)>;

    // All of them run on the window thread, and none after the Conversation is gone.
    struct Hooks {
        std::function<void(const std::string& method, Params params)> told;
        std::function<void(const std::string& method, Params params, Reply reply)> asked;
        std::function<void()> ended; // the program stopped by itself
    };

    // Nothing when the program could not be started.
    [[nodiscard]] static std::unique_ptr<Conversation> start(const platform::Command& command, Hooks hooks);
    // Says goodbye and leaves. The program is stopped a moment later when it
    // does not go by itself; nobody waits for that.
    ~Conversation();
    Conversation(const Conversation&) = delete;
    Conversation& operator=(const Conversation&) = delete;

    void tell(std::string_view method, json::Value params);

    // `read` makes something useful of the result (a Params) on another thread;
    // `use` gets that on the window thread, exactly once. It gets nothing when
    // the server refused, was too slow, or is gone. Returns a number for cancel().
    // Five parameters, one more than usual, in the order in which things happen:
    // the question, how long to wait, and the two steps with the answer.
    template <class Read, class Use>
    int ask(std::string_view method, json::Value params, float seconds, Read read, Use use) {
        using Useful = std::invoke_result_t<Read&, const Params&>;
        return send(method, std::move(params), seconds, [read = std::move(read), use = std::move(use)](const Params& result) mutable -> std::function<void()> {
            auto useful = std::make_shared<std::optional<Useful>>();
            if (result) *useful = read(result);
            return [useful, use = std::move(use)]() mutable { use(std::move(*useful)); };
        });
    }
    // Tells the server that nobody waits for this answer any more. `use` gets nothing.
    void cancel(int question);

    // Why the server refused the question whose `use` runs right now, in its
    // own words. Empty when it did not.
    [[nodiscard]] const std::string& refusal() const;
    // The end of what the program complained about, for the person at the screen.
    [[nodiscard]] std::string last_words() const;

private:
    // Called once per question, with null when there is no result. What it
    // returns runs on the window thread.
    using Prepare = std::function<std::function<void()>(const Params& result)>;
    struct Shared;

    Conversation() = default;
    int send(std::string_view method, json::Value params, float seconds, Prepare prepare);

    std::shared_ptr<Shared> m_shared;
    std::unique_ptr<platform::Process> m_process;
};

} // namespace guoi::lsp
