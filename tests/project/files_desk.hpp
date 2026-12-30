// The tree of files with just enough of a window around it, for tests that use it
// like a person.
#pragma once

#include "look/widgets.hpp"
#include "project/files_view.hpp"
#include "project/support.hpp"
#include "support/stage.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace guoi::test {

// The tree in a side bar. What the window is asked to do is written down.
struct FilesDesk {
    Project bakery;
    std::vector<std::string> notes;
    std::unique_ptr<project::Index> index;
    std::unique_ptr<project::FilesView> files;
    std::unique_ptr<Stage> stage;
    bool with_text = false; // under the tree, where a window has its code
    std::string text;

    // The files have to be there first.
    void open() {
        look::close_overlays();
        ::setenv("XDG_DATA_HOME", (bakery.outside / "data").c_str(), 1);
        index = std::make_unique<project::Index>(bakery.path.string(), [](const std::vector<std::string>&) { platform::repaint(); });
        project::FilesView::Hooks hooks;
        hooks.open = [this](const std::string& path) { note("open " + path); };
        hooks.moved = [this](const std::string& from, const std::string& to) { note("moved " + from + " " + to); };
        hooks.deleted = [this](const std::string& path) { note("deleted " + path); };
        hooks.badge = [](const std::string& path) -> std::optional<project::FilesView::Badge> {
            if (path.ends_with("orders.py")) return project::FilesView::Badge{4, 1, false};
            return std::nullopt;
        };
        files = std::make_unique<project::FilesView>(*index, hooks);
        stage = std::make_unique<Stage>([this](bamboo::Ui& ui) {
            bamboo::Element side = bamboo::div().flex_col().w(bamboo::px(250)).h(bamboo::px(500)).child(files->build(ui));
            bamboo::Element page = bamboo::div().flex_col().size_full().bg(look::tokens().frame).child(std::move(side));
            if (with_text) page.child(text_field(ui));
            return page.child(look::overlays(ui));
        });
    }
    ~FilesDesk() { ::unsetenv("XDG_DATA_HOME"); }

    [[nodiscard]] bamboo::Element text_field(bamboo::Ui& ui) {
        look::Field field;
        field.key = "text";
        field.value = text;
        field.hint = "Some text";
        field.change = [this](const std::string& now) { text = now; };
        return look::field(ui, field);
    }

    void note(const std::string& words) {
        std::string short_words = words;
        for (std::size_t at; (at = short_words.find(bakery.path.string() + "/")) != std::string::npos;) short_words.erase(at, bakery.path.string().size() + 1);
        notes.push_back(short_words);
    }
    [[nodiscard]] bool noted(const std::string& words) const { return std::ranges::find(notes, words) != notes.end(); }
    // The disk answers on a thread of its own, so everything may take a moment.
    [[nodiscard]] bool sees(const std::string& words) const {
        return soon([&] { return stage->draw_when_asked(), stage->shows(words); });
    }
    [[nodiscard]] bool loses(const std::string& words) const {
        return soon([&] { return stage->draw_when_asked(), !stage->shows(words); });
    }
    // Until the disk has nothing to do any more. For what must not happen.
    void finish() const {
        for (int i = 0; i < 3; ++i) {
            platform::settle();
            stage->draw();
        }
    }
};

} // namespace guoi::test
