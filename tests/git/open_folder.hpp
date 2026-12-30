// A folder opened the way the window does it, with the list of changes in the
// side bar, on a stage where a test clicks and types.
#pragma once

#include "git/changes_view.hpp"
#include "look/widgets.hpp"
#include "sandbox.hpp"
#include "support/stage.hpp"

#include <map>
#include <string>
#include <vector>

namespace guoi::git {

struct OpenFolder {
    std::vector<std::string> asked; // the files whose difference was asked for
    std::vector<std::string> opened;
    std::map<std::string, std::string> typed; // path and text: in an editor, and not saved yet
    bool disk_is_full = false;
    Repositories repositories;
    ChangesView changes;
    test::Stage stage; // last: it goes first, and takes the hooks of the window with it

    explicit OpenFolder(const std::string& root, int width = 260, int height = 520)
        : repositories(root, [] { platform::repaint(); }),
          changes(repositories, [this](const std::string& path) {
              asked.push_back(path);
              changes.set_shown(path);
          }),
          stage([this](bamboo::Ui& ui) { return side_bar(ui); }, width, height) {
        changes.on_open_file([this](const std::string& path) { opened.push_back(path); });
        changes.on_unsaved({.paths = [this] { return unsaved(); },
                            .save = [this](const std::vector<std::string>& paths, const std::function<void(bool)>& then) { then(save(paths)); }});
        look::close_overlays();
        rest();
    }

    bamboo::Element side_bar(bamboo::Ui& ui) {
        bamboo::Element out = bamboo::div().flex_col().size_full().bg(look::tokens().frame).px(8).py(10);
        return out.child(changes.build(ui)).child(look::overlays(ui));
    }

    [[nodiscard]] std::vector<std::string> unsaved() const {
        std::vector<std::string> out;
        for (const auto& [path, text] : typed) out.push_back(path);
        return out;
    }
    bool save(const std::vector<std::string>& paths) {
        if (disk_is_full) return false;
        for (const std::string& path : paths) {
            Sandbox::write(path, typed.at(path));
            typed.erase(path);
        }
        return true;
    }

    // Until Git has answered everything.
    void rest() {
        platform::settle();
        stage.draw();
    }
    // Something changed on disk, and the window noticed.
    void look_again() {
        repositories.refresh();
        stage.wait(4); // there is a pause between two looks
        rest();
        stage.wait(4);
        rest();
    }
    // The tick stands before the name, in the same row.
    void click_tick(std::string_view name) {
        const bamboo::Rect place = stage.place_of(name);
        REQUIRE(place.w > 0);
        stage.click(8 + 8 + 7, place.y + place.h / 2);
    }
    void write_message(std::string_view words) {
        REQUIRE(stage.click("What did you change?"));
        stage.type(words);
    }
};

} // namespace guoi::git
