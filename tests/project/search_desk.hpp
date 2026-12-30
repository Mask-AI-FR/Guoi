// The search in all files with just enough of a window around it, for tests that
// use it like a person.
#pragma once

#include "look/widgets.hpp"
#include "project/contents.hpp"
#include "project/search_view.hpp"
#include "project/support.hpp"
#include "support/stage.hpp"

#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace guoi::test {

// The search in a side bar, and just enough of a window: which files are open,
// and what somebody typed in them without saving.
struct SearchDesk {
    Project bakery;
    std::vector<std::string> notes;
    struct Open {
        text::Text text;
        bool unsaved = false;
        text::Text before = {}; // for taking the last change back
    };
    std::map<std::string, Open> open_files;
    float width = 300;
    std::unique_ptr<project::Index> index;
    std::unique_ptr<project::SearchView> search;
    std::unique_ptr<Stage> stage;

    SearchDesk() {
        bakery.write("shop/orders.py", "def total(basket):\n    price = basket.price\n    return price * 1.2\n");
        bakery.write("shop/prices.py", "PRICE = 3\n");
        bakery.write("web/cart.ts", "const cart = [];\nlet price = 0;");
    }

    void open() {
        look::close_overlays();
        index = std::make_unique<project::Index>(bakery.path.string(), [](const std::vector<std::string>&) { platform::repaint(); });
        project::SearchView::Hooks hooks;
        hooks.open = [this](const std::string& path, text::Range range) {
            notes.push_back("open " + short_path(path) + " " + std::to_string(range.start.line + 1) + ":" + std::to_string(range.start.column) + "-" +
                            std::to_string(range.end.column));
        };
        hooks.open_text = [this](const std::string& path) -> std::optional<text::Text> {
            const auto file = open_files.find(path);
            if (file == open_files.end() || !file->second.unsaved) return std::nullopt;
            return file->second.text;
        };
        hooks.replace = [this](const std::string& path, const std::vector<std::pair<text::Range, std::string>>& edits) {
            const auto file = open_files.find(path);
            if (file == open_files.end()) return false;
            text::Text& text = file->second.text;
            file->second.before = text;
            for (auto edit = edits.rbegin(); edit != edits.rend(); ++edit) {
                const std::size_t start = text.offset(edit->first.start);
                text = text.replace(start, text.offset(edit->first.end) - start, edit->second);
            }
            file->second.unsaved = true;
            notes.push_back("edited " + short_path(path));
            return true;
        };
        hooks.unsaved_files = [this] {
            std::vector<std::string> out;
            for (const auto& [path, file] : open_files) {
                if (file.unsaved) out.push_back(path);
            }
            return out;
        };
        search = std::make_unique<project::SearchView>(*index, hooks);
        stage = std::make_unique<Stage>([this](bamboo::Ui& ui) {
            bamboo::Element side = bamboo::div().flex_col().w(bamboo::px(width)).h(bamboo::px(500)).p(8).child(search->build(ui));
            return bamboo::div().flex_col().size_full().bg(look::tokens().frame).child(std::move(side)).child(look::overlays(ui));
        });
    }

    void look_for(const std::string& words) {
        search->start(words);
        stage->draw();
        stage->wait(0.5f);
    }
    // Somebody types in a file: every key draws the window.
    void type_in(const std::string& path, const std::string& text) {
        const std::string full = bakery.full(path);
        Open& file = open_files.try_emplace(full, Open{text::Text(project::read_contents(full).text)}).first->second;
        file.before = std::exchange(file.text, text::Text(text));
        file.unsaved = true;
        stage->draw();
    }
    // Takes the last change of an open file back, or makes it again.
    void take_back(const std::string& path) {
        Open& file = open_files.at(bakery.full(path));
        std::swap(file.text, file.before);
        file.unsaved = file.text.str() != project::read_contents(bakery.full(path)).text;
        stage->draw();
    }
    [[nodiscard]] std::string short_path(const std::string& path) const { return path.substr(bakery.path.string().size() + 1); }
    [[nodiscard]] bool noted(const std::string& words) const { return std::ranges::find(notes, words) != notes.end(); }
    // The search runs on threads of its own, so everything may take a moment.
    [[nodiscard]] bool sees(const std::string& words) const {
        return soon([&] { return stage->draw_when_asked(), stage->shows(words); });
    }
    [[nodiscard]] bool loses(const std::string& words) const {
        return soon([&] { return stage->draw_when_asked(), !stage->shows(words); });
    }
};

} // namespace guoi::test
