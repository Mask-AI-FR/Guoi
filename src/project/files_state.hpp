// What the tree of files remembers between two drawings. One job per file:
// files_view.cpp puts it together, files_rows.cpp draws the rows, files_keys.cpp
// is the keyboard, files_names.cpp the names typed in the tree, files_menu.cpp
// the menu and the trash, files_drag.cpp moves files with the mouse.
#pragma once

#include "platform/result.hpp"
#include "project/files_view.hpp"
#include "project/long_list.hpp"
#include "project/tree.hpp"

#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>

namespace guoi::project {

// A name somebody types right in the tree.
struct Naming {
    enum class What { file, folder, new_name };
    What what = What::file;
    std::string folder;  // where the file is, or will be
    std::string from;    // for a new name: the file that gets it
    std::string typed;
    std::string trouble; // shown under the field
    bool placed = false;       // the field is on screen
    bool had_keyboard = false; // when it no longer has it, somebody went on elsewhere
    bool went_on = false;      // with another row or field of the tree, which counts from then on
    bool busy = false;         // the disk is at work
};

struct FilesView::State : std::enable_shared_from_this<FilesView::State> {
    State(Index& project, Hooks callbacks);

    Index& index;
    const Hooks hooks;
    Tree tree;
    const std::string key; // of the list; the keyboard and the scrolling go by it
    LongList list;
    bamboo::Ui* ui = nullptr; // of the last drawing: clipboard, keyboard, pointer

    std::string chosen;       // where the keyboard is, and where new files go
    bool by_keyboard = false; // it got there with the arrows, so it shows a border
    std::string open_file;    // the one the window shows
    std::string to_reveal;    // scroll there as soon as it has a row
    bool wants_keyboard = false; // from the next drawing on

    // files_view.cpp
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element empty_page();
    void follow_changes();
    void choose(const std::string& path, bool with_keyboard);
    void point_at(const std::string& path); // with the mouse
    void open(const Entry& entry); // a click, or Enter
    void take_keyboard();
    [[nodiscard]] bool keyboard_elsewhere() const;
    void come_in(); // the keyboard, from another part of the window
    void renamed(const std::string& from, const std::string& to);

    // files_rows.cpp
    [[nodiscard]] std::optional<std::size_t> place_at(std::size_t number) const;
    [[nodiscard]] bamboo::Element row(std::size_t number);
    [[nodiscard]] bamboo::Element entry_row(const Tree::Row& row);
    [[nodiscard]] bamboo::Element note_row(const Tree::Row& row);
    [[nodiscard]] std::size_t row_count();

    // files_keys.cpp
    [[nodiscard]] bool on_key(int pressed, int action, int mods);
    [[nodiscard]] bool on_letter(char32_t letter);
    void jump_to_name(std::size_t start);
    void step_to(std::ptrdiff_t number);
    void step_right(std::size_t place);
    void step_left(std::size_t place);
    [[nodiscard]] std::optional<std::size_t> chosen_place() { return tree.place_of(chosen); }
    [[nodiscard]] const Entry* chosen_entry();
    std::string letters; // typed one after the other to jump to a name
    std::chrono::steady_clock::time_point last_letter;

    // files_names.cpp
    // Where the field stands. It takes the place of a row (the one that gets a
    // new name, or the note of an empty folder) or pushes the others down.
    struct FieldPlace {
        std::size_t row = 0;
        bool instead = false;
    };
    std::shared_ptr<Naming> naming;     // shared: the disk may be busy with one when the next field opens
    std::optional<FieldPlace> field_at; // worked out once for each drawing
    void name_new(Naming::What what, const std::string& folder);
    void name_again(const std::string& path);
    void open_field(Naming::What what, const std::string& folder);
    [[nodiscard]] std::optional<FieldPlace> field_place();
    [[nodiscard]] bamboo::Element field_row();
    [[nodiscard]] std::string field_key() const { return key + " name"; }
    [[nodiscard]] bool at_the_field() const;
    [[nodiscard]] bool names_a_folder();
    void begin_typing();
    void watch_field();
    void typed(const std::string& text);
    void accept_name();
    void send_to_disk(const std::string& path, bool folder);
    void finish_name(const std::shared_ptr<Naming>& done, const std::string& path, const platform::Result<platform::Done>& result);
    void show_named(const Naming& done, const std::string& path);
    void close_field();
    [[nodiscard]] std::string folder_for_new();
    [[nodiscard]] std::string trouble_with(const std::string& name);

    // files_menu.cpp
    void open_menu(const std::string& path, float x, float y); // the root: for the free space
    void ask_to_delete(const std::string& path);
    void delete_now(const std::string& path);
    [[nodiscard]] std::string row_after(const std::string& path);
    void show_in_file_manager(const std::string& path);

    // files_drag.cpp
    std::string dragged;      // in the air now; this and the next are worked out once for each drawing
    std::string drop_to;      // the folder that gets it
    std::string about_to_open; // the closed folder the pointer rests on
    bool rolling = false;      // looks again and again if the list has to move on
    void make_draggable(bamboo::Element& out, const Entry& entry);
    void accept_drops(bamboo::Element& out, const std::string& folder);
    void mark_target(bamboo::Element& out, const std::string& path);
    [[nodiscard]] bamboo::Element drag_label();
    void follow_drag();
    void open_after_a_rest(const std::string& folder);
    void roll();
    [[nodiscard]] float top_after_a_step() const;
    [[nodiscard]] std::string drop_folder();
    [[nodiscard]] std::string closed_folder();
    void move_into(const std::string& from, const std::string& folder, bool back);
    void offer_back(const std::string& from, const std::string& to);
};

// How far the rows of an open folder are moved in.
[[nodiscard]] float step_in(int depth);

} // namespace guoi::project
