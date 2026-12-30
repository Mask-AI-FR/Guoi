// Smart help from language servers: one small program per language that reads
// the project and answers questions about it. They talk through their input
// and output only. Guoi never downloads one without a click on Install.
#pragma once

#include "complete/completer.hpp"
#include "editor/view.hpp"
#include "syntax/language.hpp"
#include "text/text.hpp"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace guoi::lsp {

struct Place {
    std::string path;
    text::Range range;
};

struct FileEdit {
    std::string path;
    std::vector<std::pair<text::Range, std::string>> edits;
};

struct Hover {
    std::string markdown;
    std::optional<text::Range> range;
};

// The function being called, while its arguments are typed.
struct Signature {
    std::string label;    // "cost(amount: int, tax: float) -> int"
    int from = 0;         // the argument at the caret, in bytes of the label;
    int to = 0;           // both the same when there is none
    std::string markdown; // about the argument and the function
    int number = 1;       // which one of...
    int count = 1;        // ...how many ways to call it
};

enum class State {
    none,       // Guoi knows no server for this language
    missing,    // there is one, but it is not on this computer
    installing,
    asks,       // it runs parts of the project, so somebody has to say yes first
    starting,
    ready,
    failed,     // it could not start or stopped too often
    off         // turned off in the settings
};

struct Info {
    State state = State::none;
    std::string server;  // "gopls"
    std::string version; // the one Install brings
    bool found = false;  // its program is on this computer
    std::string detail;  // why it failed, or what it is doing now
    bool busy = false;   // it has been doing that for some seconds
    int percent = -1;    // how much of it is done, when somebody knows
    std::string trouble; // an error it reported by itself, such as a broken project file
    std::string install; // what Install brings, from where and how big; empty: it cannot
    std::string note;    // what somebody should know before Install
    std::string needs;   // what it needs and this computer lacks, such as "Java 21 or newer"
    std::string runs;    // what of a project it runs, such as "build.rs"
    std::string id;      // for install() and remove()
    std::string elsewhere; // who can bring it when Install cannot, one sentence
    std::vector<std::string> languages; // names, for people
    bool ours = false;   // installed by Guoi, so Guoi can remove it
    bool formats = false; // it can put code in order; known once it is ready
};

struct Recipe; // see recipe.hpp

class Servers {
public:
    struct Hooks {
        std::function<void(const std::string& path)> problems_changed;
        std::function<void()> state_changed;
        // The server asks to change files. Returns whether it was done.
        std::function<bool(const std::vector<FileEdit>&)> apply;
    };
    // `recipes` is for tests; usually those of languages/servers.json.
    Servers(std::string root, Hooks hooks, const std::vector<Recipe>* recipes = nullptr);
    ~Servers(); // stops every server
    Servers(const Servers&) = delete;
    Servers& operator=(const Servers&) = delete;

    void opened(const std::string& path, const syntax::Language& language, const text::Text& text);
    void changed(const std::string& path, const text::Text& now, const std::vector<text::Change>& changes);
    void saved(const std::string& path);
    void closed(const std::string& path);
    // Files another program changed, made or deleted.
    void changed_on_disk(const std::vector<std::string>& paths);
    [[nodiscard]] bool is_open(const std::string& path) const;

    [[nodiscard]] Info info(const syntax::Language& language) const;
    // Every server Guoi knows, by the first language it is for.
    [[nodiscard]] std::vector<Info> all() const;
    // Only after a click: this downloads a program.
    void install(const syntax::Language& language);
    void install(const std::string& id);
    void remove(const std::string& id);
    // The yes to State::asks. Holds for this folder and is remembered.
    void trust_project(const syntax::Language& language);
    void trust_project(const std::string& id);
    void restart(const syntax::Language& language);
    void restart(const std::string& id);
    void set_enabled(bool enabled);
    // For the answer to a question: does `act` when it is called, but nothing
    // once these servers are gone, because another folder was opened meanwhile.
    [[nodiscard]] std::function<void()> later(std::function<void(Servers&)> act);

    // Problems by file, newest state. Files that are not open are included.
    [[nodiscard]] const std::map<std::string, std::vector<editor::Mark>>& problems() const;
    // Goes up with every change of them.
    [[nodiscard]] std::uint64_t problems_version() const;

    // Questions. Each answers once on the window thread; an empty answer means
    // "nothing found", "no server" or "too late".
    void hover(const std::string& path, text::Position at, std::function<void(std::optional<Hover>)> answer);
    void definition(const std::string& path, text::Position at, std::function<void(std::vector<Place>)> answer);
    void references(const std::string& path, text::Position at, std::function<void(std::vector<Place>)> answer);
    // The name at this place, when it can be changed.
    void name_at(const std::string& path, text::Position at, std::function<void(std::optional<std::string>)> answer);
    // `problem` says why nothing can be changed, in the words of the server.
    void rename(const std::string& path, text::Position at, const std::string& name,
                std::function<void(std::vector<FileEdit>, const std::string& problem)> answer);
    void format(const std::string& path, int tab_size, bool tabs, std::function<void(std::vector<std::pair<text::Range, std::string>>)> answer);
    // What the function being called expects, while its arguments are typed.
    void signature(const std::string& path, text::Position at, std::function<void(std::optional<Signature>)> answer);
    // The signs that begin or continue such arguments, usually "(,".
    [[nodiscard]] std::string argument_signs(const std::string& path) const;

    // The server's suggestions, for the Completer of a file.
    [[nodiscard]] std::shared_ptr<complete::Source> suggestions();

    struct Impl; // see servers_state.hpp

private:
    std::shared_ptr<Impl> m_impl;
};

} // namespace guoi::lsp
