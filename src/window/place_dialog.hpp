// "Where?": opens a folder or a file, or says where a new text goes. One path
// field that completes what is typed, and the folder it speaks about below it.
#pragma once

#include "look/widgets.hpp"
#include "project/long_list.hpp"
#include "window/folder_content.hpp"
#include "window/lifetime.hpp"

#include <bamboo/core/app.hpp>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace guoi::window {

class PlaceDialog {
public:
    struct Wish {
        std::string title; // "Open a folder or a file"
        std::string folder; // where to begin
        std::string name;   // for saving: the name to begin with; empty for opening
        std::function<void(const std::string& path)> chosen;
    };
    void open(Wish wish);
    void close();
    [[nodiscard]] bool is_open() const { return m_open; }
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui);

private:
    [[nodiscard]] bool saving() const { return !m_wish.name.empty(); }
    void read_places();
    void look_at(const std::string& folder); // reads it
    void typed(const std::string& text);   // by hand
    void suggest(const std::string& text); // into the field, a new name ready to be typed over
    void fill(const std::string& text, std::size_t chosen_from); // into the field, chosen up to the suggested ending
    void go_on_typing(); // after something else had the keyboard
    void show(const std::string& text);    // the folder and the rows that belong to it
    void go_into(const std::string& folder);
    void go_up() { go_into(folder_above(m_typed.folder)); }
    void choose(int row);
    void complete(); // Tab
    void finish();   // Enter, and the main button
    void take(const std::string& path);
    void ask_for_folder_name();
    void make_folder(const std::string& folder);
    // The path Enter would take: the chosen row, or what is typed.
    [[nodiscard]] std::string target() const;
    [[nodiscard]] const FolderEntry* entry_named(const std::string& name) const;
    [[nodiscard]] bool can_open() const; // what is chosen or typed is there
    [[nodiscard]] bool replaces_a_file() const;

    bool on_key(int key, int mods);
    [[nodiscard]] bamboo::Element path_line(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element places_view(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element folder_view(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element row_view(bamboo::Ui& ui, int number);
    [[nodiscard]] bamboo::Element last_line(bamboo::Ui& ui);

    Wish m_wish;
    bool m_open = false;
    bool m_placed = false;
    struct Marked {
        std::size_t from = 0;
        std::size_t to = 0;
    };
    std::optional<Marked> m_fill; // the field has to take over m_text
    std::string m_text;           // "~/Projects/bak"
    std::string m_ending;         // while saving: the suggested ending, as long as nobody touched it
    TypedPath m_typed;            // the text, cut in two
    FolderContent m_content;
    bool m_reading = false;
    std::vector<FolderEntry> m_rows;
    int m_chosen = -1;
    bool m_reveal = false;
    std::vector<KnownPlace> m_places;
    int m_question = 0;
    project::LongList m_list{"place dialog"};
    Lifetime m_lifetime;
};

} // namespace guoi::window
