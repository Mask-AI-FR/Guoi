// Notices what other programs do in the folders of the project. One thread of
// its own that sleeps until something happens.
#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace guoi::project {

class Watcher {
public:
    // What happened in a short while, without repeats.
    struct News {
        std::vector<std::string> moved;   // files and folders that came, went or got another name
        std::vector<std::string> written; // files with new content
        bool lost = false;                // too much at once: anything may have changed
    };
    // `tell` runs on the watcher's own thread. Never watches more than `most` folders.
    explicit Watcher(std::function<void(News)> tell, std::size_t most = fair_share());
    ~Watcher();
    Watcher(const Watcher&) = delete;
    Watcher& operator=(const Watcher&) = delete;

    // Folders on screen must be watched; for them others are given up when the
    // system allows no more. False when it can not be watched. Any thread.
    enum class Need { must, nice };
    bool watch(const std::string& folder, Need need);
    // Stops watching a folder and everything below it.
    void forget(const std::string& folder);
    [[nodiscard]] bool watches(const std::string& folder) const;
    // False after a folder could not be watched: something may go unnoticed.
    [[nodiscard]] bool sees_all() const;
    // How many folders this computer allows, without the part other programs may want.
    [[nodiscard]] static std::size_t fair_share();

private:
    struct State;
    std::unique_ptr<State> m_state;
};

} // namespace guoi::project
