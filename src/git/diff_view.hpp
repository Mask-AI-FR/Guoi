// What changed in one file since the last commit, line by line. Or between any
// two texts of it.
#pragma once

#include "git/repository.hpp"
#include "keys/keys.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace guoi::git {

class DiffView {
public:
    // `open` jumps to a line of the file in the editor.
    DiffView(std::shared_ptr<Repository> repository, std::string path, std::function<void(const std::string& path, int line)> open);
    // Two given texts, for example what is on disk and what is typed here. The
    // names say which is which: "On disk", "Here".
    DiffView(std::string path, Versions versions, std::string before_name, std::string now_name);
    ~DiffView();
    DiffView(const DiffView&) = delete;
    DiffView& operator=(const DiffView&) = delete;
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui);
    void refresh(); // the file changed on disk
    void show(Versions versions); // other texts, for a view of two given ones
    [[nodiscard]] const std::string& path() const;
    void focus(); // the keyboard moves through the changes: F7 or Alt+Down, Shift+F7 or Alt+Up
    void set_font_size(float size);
    // "Next change" (F7) and the like, for the window's own list while this is
    // on screen: they work then wherever the keyboard is.
    [[nodiscard]] std::vector<keys::Command> commands();

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::git
