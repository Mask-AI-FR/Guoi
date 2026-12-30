// One language server at work for one project: starts it, tells it about the
// open files, asks it things, and starts it again when it stops.
#pragma once

#include "lsp/abilities.hpp"
#include "lsp/conversation.hpp"
#include "lsp/known_file.hpp"
#include "lsp/recipe.hpp"
#include "lsp/servers.hpp"
#include "lsp/watched_files.hpp"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace guoi::lsp {

class Client : public std::enable_shared_from_this<Client> {
public:
    struct Setup {
        std::string name; // "Pyright", for people
        Launch launch;
        json::Value options;  // sent once, at the start
        json::Value settings; // sent when the server asks
        std::string folder;   // where the project begins; empty: single files only
    };
    struct Hooks {
        std::function<void()> changed; // its state, or what it is doing
        std::function<void(const std::string& path, std::vector<editor::Mark> marks)> problems;
        std::function<bool(const std::vector<FileEdit>&)> apply;
        std::function<std::map<std::string, text::Text>()> open_texts; // of the whole window
    };
    Client(Setup setup, Hooks hooks);

    void start();
    [[nodiscard]] State state() const { return m_state; } // starting, ready or failed
    [[nodiscard]] std::string detail() const; // why it failed, or what it is doing now
    // It has been at one thing for a while, such as reading a project for the
    // first time. `percent` of it is done; -1 when nobody knows.
    struct Work {
        int percent = -1;
    };
    [[nodiscard]] std::optional<Work> long_work() const;
    // The last error it reported by itself, such as a broken project file, or
    // what keeps it from helping well at the moment.
    [[nodiscard]] const std::string& complaint() const { return m_complaint.empty() ? m_unwell : m_complaint; }
    // What it said it can do; nothing at all until it is ready.
    [[nodiscard]] const Abilities& abilities() const { return m_abilities; }

    void open(const std::string& path, const std::string& language, const text::Text& text);
    void change(const std::string& path, const text::Text& now, const std::vector<text::Change>& changes);
    void save(const std::string& path);
    void close(const std::string& path);
    [[nodiscard]] bool idle() const { return m_files.empty(); }
    // Another project of the same language, in another folder. It has its own
    // settings, because it has its own packages.
    void add_folder(const std::string& folder, json::Value settings);
    void files_changed(const std::vector<std::string>& paths);

    [[nodiscard]] const text::Text* text_of(const std::string& path) const;
    // {"textDocument": ..., "position": ...}, what most questions begin with.
    [[nodiscard]] json::Value about(const std::string& path) const;
    [[nodiscard]] json::Value about(const std::string& path, text::Position at) const;

    // See Conversation::ask and refusal. Nothing right away while it is not ready.
    template <class Read, class Use>
    int ask(std::string_view method, json::Value params, float seconds, Read read, Use use) {
        if (m_state != State::ready) {
            use(std::nullopt);
            return 0;
        }
        send_waiting_texts();
        return m_conversation->ask(method, std::move(params), seconds, std::move(read), std::move(use));
    }
    [[nodiscard]] std::string refusal() const;
    void cancel(int question);

private:
    struct Project {
        std::string folder;
        json::Value settings;
    };
    struct Progress {
        std::string title;
        std::string message;
        int percent = -1;
        int number = 0;     // the same token may come again for something else
        bool lasts = false; // longer than people wait without wondering
    };
    // Of one file. Kept apart, because each of the two ways brings a whole list.
    struct Problems {
        std::vector<editor::Mark> told;  // by the server, by itself
        std::vector<editor::Mark> asked; // its answer to our question
        int told_turn = 0;               // the newest list wins
        int asked_version = 0;           // of the text the answer is about
    };

    [[nodiscard]] Conversation::Hooks conversation_hooks();
    [[nodiscard]] json::Value introduction() const;
    void begin(const Abilities& abilities);
    void ended();
    void fail(std::string reason);
    void tell_changed();
    void send_waiting_texts();
    void send_text_soon();

    void told(const std::string& method, const Conversation::Params& params);
    void take_health(const json::Value& params);
    void take_progress(const json::Value& params);
    void begin_progress(const std::string& token);
    void asked(const std::string& method, const Conversation::Params& params, const Conversation::Reply& reply);
    void watch(const json::Value& registrations);
    void apply(const Conversation::Params& params, const Conversation::Reply& reply);
    [[nodiscard]] json::Value configuration(const json::Value& params) const;

    // See client_projects.cpp.
    [[nodiscard]] json::Value folders() const;
    void tell_new_folders();
    // The one a file or folder belongs to, or nothing.
    [[nodiscard]] const Project* project_of(const std::string& path) const;

    // See client_problems.cpp.
    void take_problems(const Conversation::Params& params);
    void ask_for_problems_soon(const std::string& first, bool all);
    void ask_for_problems_after(float seconds);
    void ask_for_problems();
    void answered_problems(const std::string& path, int version, std::vector<editor::Mark> marks);
    void show_problems(const std::string& path);
    void forget_problems();

    Setup m_setup;
    Hooks m_hooks;
    State m_state = State::starting;
    std::string m_reason;    // why it failed
    std::string m_complaint; // an error it told once...
    std::string m_unwell;    // ...and one it takes back when it is over
    Abilities m_abilities;
    std::unique_ptr<Conversation> m_conversation;
    std::vector<Project> m_projects;
    std::size_t m_known_projects = 0; // so many of them, the first ones, the server knows
    std::map<std::string, KnownFile> m_files;
    std::map<std::string, Problems> m_problems;
    int m_problem_turn = 0;
    int m_problem_round = 0;            // a newer round of questions ends the older one
    int m_problem_tries = 0;
    std::vector<std::string> m_unasked; // files to ask about, the next one last
    std::map<std::string, Progress> m_progress;
    int m_progress_number = 0;
    WatchedFiles m_watched;
    int m_stops = 0;
    bool m_change_waits = false;
    bool m_text_waits = false;
};

} // namespace guoi::lsp
