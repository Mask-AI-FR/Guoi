// Help for one open file: cards that explain what is under the pointer, jumping
// to where something is defined, renaming, formatting. Attach it like a Completer.
#pragma once

#include "lsp/servers.hpp"

#include "keys/keys.hpp"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::lsp {

class Help {
public:
    struct Hooks {
        std::function<void(const Place&)> open; // show this place
        // Several places to choose from, such as every use of a function.
        std::function<void(const std::string& title, const std::vector<Place>&)> choose;
        // Changes files, open or not. Returns whether it was done.
        std::function<bool(const std::vector<FileEdit>&)> apply;
    };
    // Six parameters, more than usual: each is another thing it works with, and
    // they are handed over once, where a file is opened.
    Help(editor::View& view, editor::Document& document, Servers& servers, const syntax::Language& language,
         std::string path, Hooks hooks);
    ~Help();
    Help(const Help&) = delete;
    Help& operator=(const Help&) = delete;

    void set_path(std::string path);
    // How this file is indented, for the command "Format this file".
    void set_indent(int tab_size, bool tabs);

    // To be called from the hooks with the same names in View.
    bool before_key(int key, int mods); // Escape closes a card
    void on_typed(std::string_view typed);
    void on_moved();
    void on_rest(text::Position at);
    void on_leave();
    void on_follow(text::Position at);
    // The keyboard went somewhere else: no card stays over the new place.
    void close();

    // Go to definition, find uses, rename, format, explain.
    [[nodiscard]] std::vector<keys::Command> commands();
    // The same as the command "Format this file", for formatting before a save:
    // it says nothing, and `done` always runs, also when there is no server.
    void format(int tab_size, bool tabs, std::function<void()> done);

private:
    struct State; // see help_state.hpp
    std::shared_ptr<State> m_state;
};

} // namespace guoi::lsp
