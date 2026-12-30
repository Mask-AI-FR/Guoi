// Finding (and replacing) text in every file of the project.
#pragma once

#include "project/index.hpp"
#include "text/matcher.hpp"
#include "text/text.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace guoi::project {

class SearchView {
public:
    struct Hooks {
        std::function<void(const std::string& path, text::Range range)> open;
        // The text of a file that is open and changed; nothing for the others.
        std::function<std::optional<text::Text>(const std::string& path)> open_text;
        // Replaces in an open file. False when it is not open: the view then
        // writes to disk itself.
        std::function<bool(const std::string& path, const std::vector<std::pair<text::Range, std::string>>& edits)> replace;
        // The files that are open and changed. Asked at every drawing, so that the
        // list follows what somebody types in them, or takes back.
        std::function<std::vector<std::string>()> unsaved_files;
    };
    SearchView(Index& index, Hooks hooks);
    ~SearchView();
    SearchView(const SearchView&) = delete;
    SearchView& operator=(const SearchView&) = delete;

    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui);
    void start(const std::string& words); // puts the words in the field and focuses it
    // The same with the field for the new words open. While somebody types in the
    // search it leaves their words alone and only opens or closes that field.
    void start_replacing(const std::string& words);
    // For whoever closes the folder. In the middle of "Replace all" some files
    // would keep the old words, and nobody would know which. `then` runs when
    // all of it is done, or at once when nothing is being replaced. Asked a
    // second time while it waits, it runs at once too: a disk may hang.
    void when_replaced(std::function<void()> then);

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::project
