// The Git side of the window: a message, one button, the changed files.
#pragma once

#include "git/repositories.hpp"
#include "keys/keys.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace guoi::git {

struct ChangesState;

// Git takes the files as they are on disk. What was typed and not saved is known
// to the window only.
struct UnsavedTexts {
    std::function<std::vector<std::string>()> paths; // of all such files; asked for in every build
    // Saves these and says whether all of them are on disk now. A question that
    // nobody answers may keep it from ever saying so.
    std::function<void(const std::vector<std::string>& paths, std::function<void(bool saved)> then)> save;
};

class ChangesView {
public:
    // `open_diff` shows the difference of a file. It comes for each file somebody
    // walks to with the arrow keys, so it must not take the keyboard. It comes
    // again for the same file on Enter and on a second click: then it does.
    ChangesView(Repositories& repositories, std::function<void(const std::string& path)> open_diff);
    ~ChangesView();
    ChangesView(const ChangesView&) = delete;
    ChangesView& operator=(const ChangesView&) = delete;
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui);
    void focus_message();
    // Opens the file itself, for "Open file" in the menu of a row.
    void on_open_file(std::function<void(const std::string& path)> open);
    // With this, a commit that would miss typed words asks whether to save them
    // first, and a folder without changes on disk says that something is not saved.
    void on_unsaved(UnsavedTexts unsaved);
    // The file whose difference is on screen, so its row is marked. Empty: none.
    void set_shown(const std::string& path);
    // Commit, push, get new commits, new branch: for the repository on screen.
    [[nodiscard]] std::vector<keys::Command> commands();

private:
    std::shared_ptr<ChangesState> m_state;
};

} // namespace guoi::git
