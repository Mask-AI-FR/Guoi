// The open files: reading them, showing them in tabs, letting them go.
// Closing here asks nothing; see closing.hpp for that.
#pragma once

#include "look/widgets.hpp"
#include "lsp/servers.hpp"
#include "window/content.hpp"
#include "window/lifetime.hpp"
#include "window/tabs.hpp"
#include "window/text_file.hpp"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace guoi::window {

class OpenFiles {
public:
    struct Hooks {
        std::function<void()> changed;         // a tab came, went, or looks different
        std::function<void()> shown;           // another tab is on screen
        std::function<void(TextFile&)> typed;  // the text of a file changed
        std::function<void(TextFile&)> closing;
        std::function<void(look::Question)> ask;
        std::function<void(std::string words, bool problem)> say;
    };
    struct How {
        bool guest = false;               // looked at, until something is typed
        bool focus = true;                // the text gets the keyboard
        std::optional<text::Range> at;    // the place to show
        bool make = false;                // no such file yet: begin it, saving makes it
    };
    // `text_hooks` go to every text; its `changed` is filled in here.
    OpenFiles(lsp::Servers& servers, Hooks hooks, TextFile::Hooks text_hooks);

    [[nodiscard]] Tabs& tabs() { return m_tabs; }
    [[nodiscard]] Page* current_page();
    [[nodiscard]] TextFile* current_text();
    [[nodiscard]] TextFile* text_of(const std::string& path);
    [[nodiscard]] std::vector<TextFile*> texts(); // in the order of the tabs

    // Shows the tab the file has, or reads the file and gives it one.
    void open(const std::string& path, How how);
    void open(const std::string& path) { open(path, How{}); }
    void open_new();
    // A page made elsewhere: the settings, the changes of a file.
    int put(Tab tab, bool focus = true);
    void show(int tab, bool focus = true);
    void close(int tab);
    void reopen();

    // This text is about to be written under another name. A tab that already
    // shows that file goes: it was agreed that its text is replaced. Words in it
    // that nobody saved stay, as a new text.
    void placed(TextFile& file, const std::string& path);
    // A file or a folder has another name now.
    void moved(const std::string& from, const std::string& to);
    // It went to the trash. Texts with unsaved words stay open.
    void deleted(const std::string& path);

    // Tabs from the last time. Each is read when it is first shown.
    void restore(std::vector<Tab> tabs, int shown);
    // A text the disk does not have, from a run that ended badly.
    void bring_back(const std::string& path, const std::string& title, TextContent content);

private:
    struct Request {
        std::string path;
        How how;
        int tab = 0; // the tab that waits for it; 0: it gets one when it is there
    };
    int add_tab(Tab tab);
    [[nodiscard]] int tab_with(const Request& request, int number, std::shared_ptr<Page> page);
    void read(Request request, std::uintmax_t largest = kAskFrom);
    void still_reading(int request);
    void arrived(int number, Content content);
    void ask_about_size(Request request, std::uintmax_t size);
    void give_up(const Request& request, const std::string& reason);
    void finish(const Request& request, int number, std::shared_ptr<Page> page);
    void give_way(int tab);
    [[nodiscard]] std::shared_ptr<Page> make_page(const std::string& path, Content content);
    [[nodiscard]] std::shared_ptr<TextFile> make_text(const std::string& path, TextContent content);
    void typed(TextFile& file);

    lsp::Servers& m_servers;
    Hooks m_hooks;
    TextFile::Hooks m_text_hooks;
    Tabs m_tabs;
    std::map<int, Request> m_reading;
    int m_requests = 0;
    int m_numbers = 0;   // of texts
    int m_new_texts = 0; // "New file 2"
    Lifetime m_lifetime;
};

} // namespace guoi::window
