// What the view of the changes knows and does. The drawing is in
// changes_view.cpp, the doing in changes_actions.cpp.
#pragma once

#include "git/changes_draft.hpp"
#include "git/changes_view.hpp"
#include "git/repositories.hpp"
#include "look/widgets.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::git {

inline constexpr std::string_view kMessageField = "commit message";
inline constexpr std::string_view kNameField = "author name";
inline constexpr std::string_view kEmailField = "author email";

// One repository on the desk: each keeps its own message and choices.
struct Desk {
    Draft draft;
    std::string proposed; // the message of a merge, put in by us and not by a person
    Outcome news;         // what came of the last command; no words: nothing to say
    bool just_committed = false;
    bool asks_author = false;
    std::string author;
    std::string email;
};

struct ChangesState : std::enable_shared_from_this<ChangesState> {
    explicit ChangesState(Repositories& all) : repositories(all) {}
    using Owner = std::shared_ptr<Repository>;

    Repositories& repositories;
    std::function<void(const std::string&)> open_diff;
    std::function<void(const std::string&)> open_file;
    UnsavedTexts unsaved;
    std::map<std::string, Desk> desks; // by the root of the repository
    std::string shown;                 // the file whose difference is on screen
    int cursor = -1;                   // the row the keyboard is on
    bool by_keyboard = false;          // it came there with keys, so it shows a border
    bamboo::Rect list_area;            // of the last frame
    std::string wants_field;           // the field that gets the keyboard in the next frame
    std::string in_field;              // what the message field shows
    std::shared_ptr<bamboo::Rect> chooser = std::make_shared<bamboo::Rect>();

    Desk& desk(const Repository& repository) { return desks[repository.root()]; }

    void commit(const Owner& repository);
    void save_author(const Owner& repository);
    void push(const Owner& repository);
    void pull(const Owner& repository);
    void ask_to_give_up(const Owner& repository);
    void make_branch(const Owner& repository);
    // Files of this repository with words that are typed and not saved.
    [[nodiscard]] std::vector<std::string> unsaved_in(const Repository& repository) const;
    // An answer that puts its words into the view.
    [[nodiscard]] Repository::Answer tell(const Owner& repository);

    void show(const Repository& repository, int row);
    void click(bamboo::Ui& ui, const Repository& repository, int row);
    void flip(const Repository& repository, int row);
    void choose_all(const Repository& repository, bool in);
    void choose_only(const Repository& repository, const std::string& path);
    // For a right click. Nothing when the row is gone.
    [[nodiscard]] std::vector<look::MenuItem> menu_of(bamboo::Ui& ui, const Owner& repository, int row);
    bool press(bamboo::Ui& ui, const Owner& repository, int key, int mods);
    // Fits what is kept here to a status that may be new.
    void catch_up(const Repository& repository);
    // Brings a message into the field that nobody typed there: it is empty after
    // a commit, a merge has words of its own, another project another draft.
    void fill_message(bamboo::Ui& ui, const Repository& repository);
    // True: the key was for the list and not for the text of the message.
    [[nodiscard]] bool press_in_message(bamboo::Ui& ui, const Owner& repository, int key, int mods);
    // Sees that Tab brought the keyboard into the list.
    void watch_keyboard(const bamboo::Ui& ui, const Repository& repository);

private:
    bool m_by_click = false;    // a click asked for the keyboard, it is on its way
    bool m_had_keyboard = false;
    int m_steps = 0;            // of the arrow keys

    void ask_to_save(const Owner& repository, const std::vector<std::string>& paths);
    void send(const Owner& repository);
    void committed(const Owner& repository, const Outcome& outcome);
    bool move(bamboo::Ui& ui, const Owner& repository, int key);
    bool press_on_file(const Owner& repository, int key);
    void show_soon(const Owner& repository);
};

} // namespace guoi::git
