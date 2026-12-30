// Open files without a window: what a person sees and answers is written down
// here, and the test answers.
#pragma once

#include "lsp/recipe.hpp"
#include "lsp/servers.hpp"
#include "platform/tasks.hpp"
#include "window/closing.hpp"
#include "window/disk_watch.hpp"
#include "window/open_files.hpp"
#include "window/saver.hpp"
#include "window/temporary_folder.hpp"

#include <doctest/doctest.h>

#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace guoi::test {

struct Desk {
    TemporaryFolder folder;
    std::deque<look::Question> questions;
    std::vector<std::string> messages;
    std::vector<std::string> typed; // where the texts are that the notes for a crash hear about
    std::vector<std::function<void()>> timers;
    std::string place_for_new; // what the person answers to "where?"
    std::vector<lsp::Recipe> recipes; // none: no smart help, whatever this computer has

    lsp::Servers servers{folder.path(), {[](const std::string&) {}, [] {}, [](const std::vector<lsp::FileEdit>&) { return false; }}, &recipes};
    window::OpenFiles files{servers,
                            {.changed = [] {},
                             .shown = [] {},
                             .typed = [this](window::TextFile& file) { typed.push_back(file.path()); },
                             .closing = [](window::TextFile&) {},
                             .ask = [this](look::Question question) { questions.push_back(std::move(question)); },
                             .say = [this](std::string words, bool) { messages.push_back(std::move(words)); }},
                            {.moved = [] {}, .open = [](const lsp::Place&) {}, .choose = {}, .apply = {}, .menu = {}, .zoom = {}}};
    window::Saver saver{{.ask = [this](look::Question question) { questions.push_back(std::move(question)); },
                         .say = [this](std::string words, bool) { messages.push_back(std::move(words)); },
                         .choose_place = [this](window::TextFile&, const std::function<void(const std::string&)>& chosen) {
                             if (!place_for_new.empty()) chosen(place_for_new);
                         },
                         .placed = [this](window::TextFile& file, const std::string& path) { files.placed(file, path); },
                         .compare = [](window::TextFile&) {},
                         .saved = [](window::TextFile&) {}}};
    window::Closing closing{files, saver, [this](look::Question question) { questions.push_back(std::move(question)); }};
    window::DiskWatch disk{{.texts = [this] { return files.texts(); },
                            .text_of = [this](const std::string& path) { return files.text_of(path); },
                            .say = [this](std::string words, bool) { messages.push_back(std::move(words)); },
                            .changed = [] {},
                            .only_copy = [](window::TextFile&) {}}};

    explicit Desk(std::vector<lsp::Recipe> smart_help = {}) : recipes(std::move(smart_help)) {
        platform::set_window_hooks({[] {}, [] {}, [this](float, std::function<void()> task) { timers.push_back(std::move(task)); }});
    }
    ~Desk() {
        platform::settle();
        platform::set_window_hooks({});
    }

    // Opens a file and waits until it is there.
    window::TextFile& open(const std::string& path, bool guest = false) {
        files.open(path, {.guest = guest});
        platform::settle();
        window::TextFile* file = files.text_of(path);
        REQUIRE(file);
        return *file;
    }
    static void type(window::TextFile& file, const std::string& words) {
        const std::size_t at = file.document().cursors().back().head;
        const editor::Cursor after{at + words.size(), at + words.size()};
        file.document().apply({{at, 0, words}}, {after});
    }
    bool save(window::TextFile& file) {
        // The answer can come much later, after a question to the person.
        const auto saved = std::make_shared<bool>(false);
        saver.save(file, [saved](bool done) { *saved = done; });
        platform::settle();
        return *saved;
    }
    // Somebody else writes. The second word differs in time as well as in text.
    void look_at_disk() {
        disk.look();
        platform::settle();
    }
    void let_time_pass() {
        for (const auto& task : std::exchange(timers, {})) task();
        platform::settle();
    }
    // Chooses an answer of the oldest question by its words.
    void answer(const std::string& words) {
        REQUIRE_FALSE(questions.empty());
        const look::Question question = std::move(questions.front());
        questions.pop_front();
        for (const look::Button& one : question.answers) {
            if (one.words != words) continue;
            if (one.click) one.click();
            platform::settle();
            return;
        }
        FAIL("no such answer: " << words);
    }
    [[nodiscard]] std::vector<std::string> tab_names() {
        std::vector<std::string> out;
        for (const window::TabName& name : files.tabs().names()) out.push_back(name.folder.empty() ? name.name : name.name + " " + name.folder);
        return out;
    }
};

} // namespace guoi::test
