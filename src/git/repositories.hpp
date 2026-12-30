// Every repository of the open folder. Often that is one: the folder itself, or
// the one it lies in. A folder that holds several projects has one per project;
// the side bar and the status bar then show the one the open file belongs to.
#pragma once

#include "git/repository.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace guoi::git {

class Repositories {
public:
    // Looks for them on a helper thread. `changed` runs on the window thread
    // when one was found or has news.
    Repositories(std::string folder, std::function<void()> changed);
    ~Repositories();
    Repositories(const Repositories&) = delete;
    Repositories& operator=(const Repositories&) = delete;

    [[nodiscard]] const std::vector<std::shared_ptr<Repository>>& all() const; // by name
    [[nodiscard]] bool looked() const; // false until the first search is over
    [[nodiscard]] std::shared_ptr<Repository> of(const std::string& path) const; // nothing: not in Git
    // The one on screen. Nothing when the folder has no Git at all.
    [[nodiscard]] std::shared_ptr<Repository> current() const;
    void choose(const std::string& root);

    // Files changed on disk. Only their repositories are asked again; an empty
    // list asks all.
    void refresh(const std::vector<std::string>& paths = {});
    [[nodiscard]] const FileChange* change_of(const std::string& path) const;
    [[nodiscard]] int changed_files() const; // in all of them

    // git init in the open folder.
    void create(Repository::Answer answer);

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::git
