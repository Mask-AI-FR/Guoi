#include "window/place_dialog.hpp"

#include "keys/keys.hpp"
#include "look/keyboard.hpp"
#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "project/file_work.hpp"
#include "settings/settings.hpp"

#include <algorithm>
#include <utility>

namespace guoi::window {

namespace {

std::string shown_folder(const std::string& folder) {
    const std::string shown = platform::shown(folder);
    return shown.ends_with('/') ? shown : shown + "/";
}

} // namespace

void PlaceDialog::open(Wish wish) {
    m_wish = std::move(wish);
    m_open = true;
    m_placed = false;
    m_content = {};
    m_rows.clear();
    read_places();
    suggest(shown_folder(m_wish.folder) + m_wish.name);
}

void PlaceDialog::close() {
    if (!m_open) return;
    m_open = false;
    ++m_question;
    if (m_placed) look::give_keyboard_back();
    platform::repaint();
}

void PlaceDialog::read_places() {
    platform::in_background([before = settings::remembered().folders] { return known_places(before); },
                            m_lifetime.guard([this](std::vector<KnownPlace> places) {
                                m_places = std::move(places);
                                platform::repaint();
                            }));
}

// ── What is typed and what is shown ────────────────────────────────────────

void PlaceDialog::suggest(const std::string& text) {
    const std::size_t name = text.rfind('/') + 1;
    const std::size_t dot = text.rfind('.');
    m_ending = saving() && dot != std::string::npos && dot > name ? text.substr(dot) : std::string();
    fill(text, saving() ? name : text.size());
}

void PlaceDialog::fill(const std::string& text, std::size_t chosen_from) {
    m_fill = Marked{chosen_from, text.size() - m_ending.size()};
    look::hold_typing(); // what is typed before the field shows this belongs behind it
    show(text);
}

// A name nobody touched is ready to be typed over again.
void PlaceDialog::go_on_typing() {
    if (m_typed.name == m_wish.name) return suggest(m_text);
    fill(m_text, m_text.size() - m_ending.size());
}

void PlaceDialog::typed(const std::string& text) {
    std::string meant = from_last_beginning(text);
    if (has_own_ending(m_typed.name, meant.substr(meant.rfind('/') + 1), m_ending)) meant.resize(meant.size() - std::exchange(m_ending, {}).size());
    if (!meant.ends_with(m_ending)) m_ending.clear(); // changed by hand: no suggestion any more
    if (meant == text) return show(text);
    fill(meant, meant.size() - m_ending.size());
}

void PlaceDialog::show(const std::string& text) {
    m_text = text;
    m_typed = cut_path(text, platform::home_folder().string());
    if (m_typed.folder != m_content.path) return look_at(m_typed.folder);
    // The name of a new file is no search: every folder stays to be chosen.
    m_rows = fitting(m_content.entries, saving() ? std::string() : m_typed.name);
    m_chosen = !saving() && !m_typed.name.empty() && !m_rows.empty() ? 0 : -1;
    m_reveal = true;
    platform::repaint();
}

void PlaceDialog::look_at(const std::string& folder) {
    m_reading = true;
    m_chosen = -1;
    platform::in_background([folder] { return read_folder(folder); }, m_lifetime.guard([this, question = ++m_question](FolderContent content) {
        if (question != m_question) return;
        m_reading = false;
        m_content = std::move(content);
        show(m_text);
    }));
    platform::repaint();
}

void PlaceDialog::go_into(const std::string& folder) { suggest(shown_folder(folder) + (saving() ? m_typed.name : std::string())); }

void PlaceDialog::choose(int row) {
    m_chosen = std::clamp(row, -1, static_cast<int>(m_rows.size()) - 1);
    m_reveal = true;
    platform::repaint();
}

const FolderEntry* PlaceDialog::entry_named(const std::string& name) const {
    const auto found = std::ranges::find(m_content.entries, name, &FolderEntry::name);
    return found == m_content.entries.end() ? nullptr : &*found;
}

std::string PlaceDialog::target() const {
    if (m_chosen >= 0) return joined(m_typed.folder, m_rows[static_cast<std::size_t>(m_chosen)].name);
    return m_typed.name.empty() ? m_typed.folder : joined(m_typed.folder, m_typed.name);
}

bool PlaceDialog::can_open() const {
    if (!m_content.trouble.empty()) return false;
    return m_chosen >= 0 || m_typed.name.empty() || entry_named(m_typed.name);
}

bool PlaceDialog::replaces_a_file() const {
    const FolderEntry* entry = saving() && m_chosen < 0 ? entry_named(m_typed.name) : nullptr;
    return entry && !entry->folder;
}

// ── Answers ────────────────────────────────────────────────────────────────

void PlaceDialog::complete() {
    if (m_rows.empty()) return;
    const FolderEntry& entry = m_rows[static_cast<std::size_t>(std::max(m_chosen, 0))];
    if (entry.folder) go_into(joined(m_typed.folder, entry.name));
    else suggest(shown_folder(m_typed.folder) + entry.name);
}

void PlaceDialog::finish() {
    if (m_reading || !m_content.trouble.empty()) return;
    if (!saving()) {
        if (can_open()) take(target());
        return;
    }
    // A chosen row while saving is a step on the way, not the answer.
    if (m_chosen >= 0) return complete();
    if (m_typed.name.empty()) return;
    const FolderEntry* entry = entry_named(m_typed.name);
    if (entry && entry->folder) return go_into(joined(m_typed.folder, entry->name));
    take(target());
}

void PlaceDialog::take(const std::string& path) {
    const auto chosen = m_wish.chosen;
    close();
    chosen(path);
}

void PlaceDialog::ask_for_folder_name() {
    look::Question question;
    question.title = "New folder in " + platform::shown(m_typed.folder);
    question.wants_text = true;
    question.hint = "Name";
    question.check = [this](const std::string& name) {
        if (name.find('/') != std::string::npos) return std::string("A name cannot have a / in it");
        return entry_named(name) ? "There is already something with this name" : std::string();
    };
    const auto make = m_lifetime.guard([this, folder = m_typed.folder] {
        if (const std::string name = look::answer_text(); !name.empty()) make_folder(joined(folder, name));
    });
    question.answers = {{.words = "Make folder", .main = true, .click = make}, {.words = "Cancel"}};
    look::ask(std::move(question));
}

void PlaceDialog::make_folder(const std::string& folder) {
    platform::in_background([folder] { return project::make_folder(folder); },
                            m_lifetime.guard([this, folder](const platform::Result<platform::Done>& made) {
                                if (!made) return look::say("Could not make the folder. " + made.reason(), true);
                                if (m_open) go_into(folder);
                            }));
}

bool PlaceDialog::on_key(int key, int mods) {
    const int page = static_cast<int>(m_list.rows_per_page());
    if (mods == keys::kAlt && key == keys::kUp) return go_up(), true;
    if (mods != 0) return false;
    switch (key) {
    case keys::kDown: return choose(m_chosen + 1), true;
    case keys::kUp: return choose(m_chosen - 1), true;
    case keys::kPageDown: return choose(m_chosen + page), true;
    case keys::kPageUp: return choose(std::max(0, m_chosen - page)), true;
    case keys::kTab: return complete(), true;
    case keys::kEnter:
    case keys::kNumberPadEnter: return finish(), true;
    case keys::kEscape: return close(), true;
    default: return false;
    }
}

} // namespace guoi::window
