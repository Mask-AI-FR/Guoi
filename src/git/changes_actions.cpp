#include "git/branch_question.hpp"
#include "git/changes_list.hpp"
#include "git/changes_state.hpp"
#include "git/plain_words.hpp"
#include "git/undo_question.hpp"
#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <utility>

namespace guoi::git {

namespace {

bool is_enter(int key) { return key == keys::kEnter || key == keys::kNumberPadEnter; }

} // namespace

Repository::Answer ChangesState::tell(const Owner& repository) {
    return [weak = weak_from_this(), repository](const Outcome& outcome) {
        const auto self = weak.lock();
        if (!self) return;
        Desk& desk = self->desk(*repository);
        desk.news = outcome;
        desk.just_committed = false;
        platform::repaint();
    };
}

// The way to a commit: a name for it, saved files, then Git.
void ChangesState::commit(const Owner& repository) {
    Desk& own = desk(*repository);
    const Status& status = repository->status();
    if (!commit_button(own.draft, status, repository->working()).enabled) return;
    repositories.choose(repository->root()); // from now on no other comes in its place
    if (!status.knows_author) {
        own.asks_author = true;
        wants_field = kNameField;
        platform::repaint();
        return;
    }
    const std::vector<std::string> chosen = chosen_files(own.draft, status);
    std::vector<std::string> typed = unsaved_in(*repository);
    std::erase_if(typed, [&chosen](const std::string& path) { return std::find(chosen.begin(), chosen.end(), path) == chosen.end(); });
    if (typed.empty()) send(repository);
    else ask_to_save(repository, typed);
}

std::vector<std::string> ChangesState::unsaved_in(const Repository& repository) const {
    if (!unsaved.paths || !unsaved.save) return {};
    std::vector<std::string> out = unsaved.paths();
    std::erase_if(out, [this, &repository](const std::string& path) { return repositories.of(path).get() != &repository; });
    return out;
}

// Without a word about it, the commit would miss what the person sees on the
// screen, and they would find out much later.
void ChangesState::ask_to_save(const Owner& repository, const std::vector<std::string>& paths) {
    look::Question question;
    question.title = "Save " + names(paths) + " first?";
    question.body = "What you typed there is not saved yet, so this commit would not have it.";
    look::Button without{.words = "Commit without it", .click = [self = shared_from_this(), repository] { self->send(repository); }};
    look::Button save{.words = "Save and commit", .main = true};
    const auto then = [weak = weak_from_this(), repository, paths](bool saved) {
        const auto self = weak.lock();
        if (!self) return;
        if (saved) return self->send(repository);
        self->tell(repository)({false, "Nothing is committed yet, because " + names(paths) + " could not be saved."});
    };
    save.click = [self = shared_from_this(), paths, then] { self->unsaved.save(paths, then); };
    question.answers = {{.words = "Cancel"}, std::move(without), std::move(save)};
    look::ask(std::move(question));
}

// The commit itself, when there is nothing left to ask.
void ChangesState::send(const Owner& repository) {
    Desk& own = desk(*repository);
    const Status& status = repository->status();
    // Git may have looked at the files again while somebody was answering.
    if (!commit_button(own.draft, status, repository->working()).enabled) return;
    own.news = {};
    const auto answer = [weak = weak_from_this(), repository](const Outcome& outcome) {
        if (const auto self = weak.lock()) self->committed(repository, outcome);
    };
    if (status.busy == "rebase") repository->finish(answer);
    else repository->commit(own.draft.message, chosen_files(own.draft, status), answer);
    platform::repaint();
}

void ChangesState::committed(const Owner& repository, const Outcome& outcome) {
    Desk& own = desk(*repository);
    own.news = outcome;
    own.just_committed = outcome.good;
    if (outcome.good) {
        own.draft.message.clear();
        own.proposed.clear();
    }
    platform::repaint();
}

void ChangesState::save_author(const Owner& repository) {
    Desk& own = desk(*repository);
    repository->set_author(own.author, own.email, [weak = weak_from_this(), repository](const Outcome& outcome) {
        const auto self = weak.lock();
        if (!self) return;
        Desk& desk = self->desk(*repository);
        desk.asks_author = !outcome.good;
        desk.news = outcome.good ? Outcome{} : outcome;
        if (outcome.good) self->commit(repository);
        platform::repaint();
    });
}

void ChangesState::push(const Owner& repository) {
    repository->push(tell(repository));
    platform::repaint();
}

void ChangesState::pull(const Owner& repository) {
    repository->pull(tell(repository));
    platform::repaint();
}

void ChangesState::make_branch(const Owner& repository) { ask_for_branch(repository, tell(repository)); }

void ChangesState::ask_to_give_up(const Owner& repository) {
    look::Question question;
    const std::string busy = repository->status().busy;
    question.title = busy == "merge" ? "Give up the merge?" : "Give up what was started?";
    // Only a rebase puts back every file.
    const std::string where = busy == "merge" ? "into the files of the merge" : busy == "rebase" ? "since then" : "into the files of that commit";
    question.body = "Everything goes back to how it was before. What you typed " + where + " goes to the trash.";
    look::Button go{.words = "Give up", .main = true, .click = [self = shared_from_this(), repository] { repository->give_up(self->tell(repository)); }};
    question.answers = {{.words = "Cancel"}, std::move(go)};
    look::ask(std::move(question));
}

void ChangesState::show(const Repository& repository, int row) {
    const auto& files = repository.status().files;
    if (row < 0 || row >= static_cast<int>(files.size())) return;
    cursor = row;
    shown = files[static_cast<std::size_t>(row)].path;
    repositories.choose(repository.root());
    open_diff(shown);
    platform::repaint();
}

void ChangesState::click(bamboo::Ui& ui, const Repository& repository, int row) {
    const std::string before = shown;
    show(repository, row);
    by_keyboard = false;
    // The keyboard comes along, so the arrow keys go on from here. But not out
    // of a sentence somebody is writing, and not when this was the second click:
    // then the difference itself takes it.
    if (shown == before || ui.focused_edit_key() == kMessageField) return;
    m_by_click = true;
    ui.request_focus(std::string(kChangesList));
}

void ChangesState::flip(const Repository& repository, int row) {
    const auto& files = repository.status().files;
    if (row < 0 || row >= static_cast<int>(files.size())) return;
    const FileChange& change = files[static_cast<std::size_t>(row)];
    if (!can_choose(repository.status(), change)) return;
    std::set<std::string>& left_out = desk(repository).draft.left_out;
    if (left_out.erase(change.path) == 0) left_out.insert(change.path);
    platform::repaint();
}

void ChangesState::choose_all(const Repository& repository, bool in) {
    std::set<std::string>& left_out = desk(repository).draft.left_out;
    left_out.clear();
    if (in) return platform::repaint();
    for (const FileChange& change : repository.status().files) left_out.insert(change.path);
    platform::repaint();
}

void ChangesState::choose_only(const Repository& repository, const std::string& path) {
    choose_all(repository, false);
    desk(repository).draft.left_out.erase(path);
}

std::vector<look::MenuItem> ChangesState::menu_of(bamboo::Ui& ui, const Owner& repository, int row) {
    const auto& files = repository->status().files;
    if (row < 0 || row >= static_cast<int>(files.size())) return {};
    const FileChange change = files[static_cast<std::size_t>(row)];
    const auto self = shared_from_this();
    const bool deleted = change.what == What::deleted;
    std::vector<look::MenuItem> items;
    items.push_back({.words = "Show changes", .icon = "BranchCompare", .run = [self, repository, row] { self->show(*repository, row); }});
    if (open_file && !deleted && !change.own_project) items.push_back({.words = "Open file", .icon = "Open", .run = [self, path = change.path] { self->open_file(path); }});
    items.push_back({.words = "Copy path", .icon = "Copy", .run = [&ui, path = change.path] { ui.set_clipboard_text(path); }});
    if (repository->status().busy.empty() && files.size() > 1) {
        items.push_back({});
        items.push_back({.words = "Commit only this file", .run = [self, repository, path = change.path] { self->choose_only(*repository, path); }});
        items.push_back({.words = "Choose all files", .run = [self, repository] { self->choose_all(*repository, true); }});
        items.push_back({.words = "Choose no file", .run = [self, repository] { self->choose_all(*repository, false); }});
    }
    items.push_back({});
    items.push_back({.words = words_for_undo(change.what), .shortcut = "Del", .icon = "ArrowUndo", .enabled = !change.own_project, .risky = !deleted, .run = [repository, change] { ask_to_undo(repository, change); }});
    return items;
}

// Walking through the files shows each one, but not those a held key runs past.
void ChangesState::show_soon(const Owner& repository) {
    constexpr float kRest = 0.12f; // seconds
    platform::after(kRest, [weak = weak_from_this(), repository, step = ++m_steps] {
        const auto self = weak.lock();
        const auto& files = repository->status().files;
        if (!self || self->m_steps != step || self->cursor < 0 || self->cursor >= static_cast<int>(files.size())) return;
        if (files[static_cast<std::size_t>(self->cursor)].path != self->shown) self->show(*repository, self->cursor);
    });
}

bool ChangesState::move(bamboo::Ui& ui, const Owner& repository, int key) {
    const int last = static_cast<int>(repository->status().files.size()) - 1;
    if (last < 0) return false; // a merge can be finished without any changed file
    const int page = std::max(1, static_cast<int>(list_area.h / look::kRow) - 1);
    int to = cursor;
    switch (key) {
    case keys::kDown: to += 1; break;
    case keys::kUp: to -= 1; break;
    case keys::kPageDown: to += page; break;
    case keys::kPageUp: to -= page; break;
    case keys::kHome: to = 0; break;
    case keys::kEnd: to = last; break;
    default: return false;
    }
    cursor = std::clamp(to, 0, last);
    by_keyboard = true;
    const float y = static_cast<float>(cursor) * look::kRow;
    const float scrolled = ui.scroll_offset(kChangesList);
    if (y < scrolled) ui.set_scroll_offset(kChangesList, y);
    if (y + look::kRow > scrolled + list_area.h) ui.set_scroll_offset(kChangesList, y + look::kRow - list_area.h);
    show_soon(repository);
    platform::repaint();
    return true;
}

bool ChangesState::press(bamboo::Ui& ui, const Owner& repository, int key, int mods) {
    if (key == keys::kTab) {
        look::next_control(ui, mods == keys::kShift);
        return true;
    }
    if (mods == keys::kCtrl && is_enter(key)) {
        commit(repository);
        return true;
    }
    if (mods != 0 || repository->status().files.empty()) return false;
    return move(ui, repository, key) || press_on_file(repository, key);
}

// The keys that do something with the file the keyboard is on.
bool ChangesState::press_on_file(const Owner& repository, int key) {
    const auto& files = repository->status().files;
    if (cursor < 0 || cursor >= static_cast<int>(files.size())) return false;
    const FileChange& change = files[static_cast<std::size_t>(cursor)];
    if (is_enter(key)) {
        // Asked for twice: the second time the difference gets the keyboard.
        if (shown != change.path) show(*repository, cursor);
        show(*repository, cursor);
        return true;
    }
    if (key == ' ') flip(*repository, cursor);
    else if (key == keys::kDelete) ask_to_undo(repository, change);
    else return false;
    return true;
}

// The keyboard is in the message right after the changes were opened. While that
// is empty it has no use for the arrow keys, and the list has.
bool ChangesState::press_in_message(bamboo::Ui& ui, const Owner& repository, int key, int mods) {
    if (mods != 0 || !desk(*repository).draft.message.empty()) return false;
    if (is_enter(key)) return true; // an empty first line says nothing
    if ((key != keys::kDown && key != keys::kUp) || !move(ui, repository, key)) return false;
    ui.request_focus(std::string(kChangesList));
    return true;
}

void ChangesState::watch_keyboard(const bamboo::Ui& ui, const Repository& repository) {
    const bool has_it = ui.surface_focused(kChangesList);
    if (has_it && !m_had_keyboard) {
        by_keyboard = !std::exchange(m_by_click, false);
        if (cursor < 0 && !repository.status().files.empty()) cursor = 0;
    }
    m_had_keyboard = has_it;
}

// While the field has the keyboard it holds its words itself, and what the view
// says does not count.
void ChangesState::fill_message(bamboo::Ui& ui, const Repository& repository) {
    const std::string& message = desk(repository).draft.message;
    if (message == in_field) return;
    in_field = message;
    if (ui.focused_edit_key() == kMessageField) look::fill_field(ui, std::string(kMessageField), message, message.size(), message.size());
}

void ChangesState::catch_up(const Repository& repository) {
    Desk& own = desk(repository);
    const Status& status = repository.status();
    forget_gone_files(own.draft, status);
    cursor = std::min(cursor, static_cast<int>(status.files.size()) - 1);
    if (own.proposed == status.proposed_message) return;
    // Only what we put in ourselves is replaced, never what a person wrote.
    if (own.draft.message == own.proposed) own.draft.message = status.proposed_message;
    own.proposed = status.proposed_message;
}

} // namespace guoi::git
