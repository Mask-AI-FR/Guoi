// The tree of files in the side bar.
#pragma once

#include "project/index.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace guoi::project {

class FilesView {
public:
    // What a row shows on its right, from Git.
    struct Badge {
        int added = 0;
        int removed = 0;
        bool is_new = false;
    };
    struct Hooks {
        std::function<void(const std::string& path)> open;
        std::function<void(const std::string& from, const std::string& to)> moved; // renamed or moved
        std::function<void(const std::string& path)> deleted;                      // now in the trash
        std::function<void(const std::string& folder)> open_terminal;
        std::function<std::optional<Badge>(const std::string& path)> badge;
    };
    FilesView(Index& index, Hooks hooks);
    ~FilesView();
    FilesView(const FilesView&) = delete;
    FilesView& operator=(const FilesView&) = delete;

    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui);
    // Opens the folders above a file and marks its row.
    void show(const std::string& path);
    // The keyboard goes to the row of the shown file, else to the first one.
    void focus();
    void new_file();   // asks for a name in the tree, in the chosen folder
    void new_folder();

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::project
