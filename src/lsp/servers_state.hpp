// The inside of Servers, shared by the files that implement it.
#pragma once

#include "lsp/client.hpp"
#include "lsp/recipe.hpp"
#include "lsp/servers.hpp"
#include "platform/tasks.hpp"

#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace guoi::lsp {

struct Servers::Impl : std::enable_shared_from_this<Servers::Impl> {
    // One entry of the list of servers, and what became of it here.
    struct Slot {
        const Recipe* recipe = nullptr;
        bool looked = false;  // for its program on this computer...
        bool looking = false; // ...or somebody is doing that now
        std::chrono::steady_clock::time_point looked_at;
        std::optional<Launch> launch;
        std::string lacks; // the program it needs that is not there
        std::string asks;  // the folder somebody has to trust before it starts
        int yes_count = 0; // settings::yes_count() at that look
        std::shared_ptr<Client> client;
        bool installing = false;
        std::string detail; // how far the installation is, or why it failed
        platform::Cancel cancel;
    };
    struct OpenFile {
        const syntax::Language* language = nullptr;
        text::Text text;
        Slot* slot = nullptr;
        int turn = 0; // of its last opening, no two have the same
    };
    struct Found {
        std::optional<Launch> launch;
        std::string lacks;
        std::string asks;
        int yes_count = 0;
        std::string folder;
        json::Value options;
        json::Value settings;
    };

    std::string root;
    Hooks hooks;
    const std::vector<Recipe>& recipes;
    bool enabled = true;
    std::map<std::string, Slot> slots; // by the id of the recipe
    std::map<std::string, OpenFile> files;
    int turns = 0;
    std::map<std::string, std::vector<editor::Mark>> problems;
    std::uint64_t problems_version = 0;
    std::map<std::string, const Recipe*> found_by; // whose problems these are

    Impl(std::string folder, Hooks wanted, const std::vector<Recipe>& all);

    [[nodiscard]] Slot* slot_for(const syntax::Language& language);
    [[nodiscard]] Slot* slot_by_id(const std::string& id);
    [[nodiscard]] Info describe(const Slot& slot) const;
    [[nodiscard]] State state_of(const Slot& slot) const;

    // Looks for the program of a server and starts it for the files that wait.
    void wake(Slot& slot, const std::string& path);
    void trust(const Slot& slot);
    void start(Slot& slot, Found found);
    [[nodiscard]] Client::Hooks hooks_for(const Slot& slot);
    void open(const std::string& path, OpenFile& file);
    void open_in(const std::string& path, int turn, const std::string& folder, json::Value settings);
    void drop(Slot& slot); // stops it and forgets what it said
    void restart(Slot& slot);
    void drop_when_idle(Slot& slot);
    void set_problems(const Slot& slot, const std::string& path, std::vector<editor::Mark> marks);

    // Those that come with the same download, `slot` too.
    [[nodiscard]] std::vector<Slot*> together_with(const Slot& slot);
    [[nodiscard]] std::string file_of(const Slot& slot) const; // one it should help with
    void install(Slot& slot);
    void installed(Slot& slot, const std::string& problem);
    void remove(Slot& slot);

    struct Ready {
        std::shared_ptr<Client> client;
        const text::Text* text = nullptr;
    };
    // The server at work for an open file, or nothing.
    [[nodiscard]] std::optional<Ready> ready_for(const std::string& path) const;
    [[nodiscard]] std::map<std::string, text::Text> open_texts() const;
};

} // namespace guoi::lsp
