// The part of a workspace that deals with the disk: saving, notes for a
// crash, changes made by others, and how everything looked the last time.
#include "window/workspace.hpp"

#include "platform/tasks.hpp"
#include "settings/settings.hpp"
#include "window/edit_on_disk.hpp"

#include <filesystem>
#include <utility>

namespace guoi::window {

namespace {

std::string files_in_words(int count) { return count == 1 ? "one file" : std::to_string(count) + " files"; }

} // namespace

Saver::Hooks Workspace::saver_hooks() {
    return {.ask = look::ask,
            .say = look::say,
            .choose_place = [this](TextFile& file, std::function<void(const std::string&)> chosen) { m_hooks.choose_place(file, std::move(chosen)); },
            .placed = [this](TextFile& file, const std::string& path) {
                m_files->placed(file, path);
                if (m_parts->index) m_parts->index->touched({path});
            },
            .compare = [this](TextFile& file) { compare(file); },
            .saved = [this](TextFile& file) { saved(file); }};
}

DiskWatch::Hooks Workspace::disk_hooks() {
    return {.texts = [this] { return m_files->texts(); },
            .text_of = [this](const std::string& path) { return m_files->text_of(path); },
            .say = look::say,
            .changed = [this] { tabs_changed(); },
            .only_copy = [this](TextFile& file) { keep_note(file); }};
}

void Workspace::tabs_changed() {
    if (m_session) m_session->changed();
    platform::repaint();
}

void Workspace::keep_note(TextFile& file) {
    if (!file.unsaved()) return m_recovery.forget(file.number());
    const std::vector<TabName> names = m_files->tabs().names();
    Note note{file.path(), {}, file.text(), file.format(), file.stamp()};
    for (std::size_t i = 0; i < names.size(); ++i) {
        const Tab& tab = m_files->tabs().all()[i];
        if (tab.page.get() == &file) note.title = tab.title;
    }
    m_recovery.typed(file.number(), std::move(note));
}

void Workspace::saved(TextFile& file) {
    if (!file.unsaved()) m_recovery.forget(file.number());
    m_parts->servers->saved(file.path());
    if (m_parts->repositories) m_parts->repositories->refresh({file.path()});
    // Settings can be typed as well as clicked.
    if (file.path() == settings::file_path()) settings::load();
    tabs_changed();
}

void Workspace::changed_on_disk(const std::vector<std::string>& paths) {
    m_disk->look(paths);
    m_parts->servers->changed_on_disk(paths);
    if (m_parts->repositories) m_parts->repositories->refresh(paths);
    for (const Tab& tab : m_files->tabs().all()) {
        if (tab.page) tab.page->changed_on_disk(paths);
    }
    platform::repaint();
}

// For a commit, which takes the files as they are on disk. A file that somebody
// deleted has no typed words: saving it here would bring it back.
std::vector<std::string> Workspace::typed_texts() {
    std::vector<std::string> out;
    for (const TextFile* file : m_files->texts()) {
        if (file->touched() && !file->path().empty()) out.push_back(file->path());
    }
    return out;
}

void Workspace::save_texts(const std::vector<std::string>& paths, Saver::Then then) {
    std::vector<TextFile*> files;
    for (const std::string& path : paths) {
        if (TextFile* file = m_files->text_of(path)) files.push_back(file);
    }
    m_saver.save_all(files, std::move(then));
}

void Workspace::window_came_back() {
    if (m_parts->index) m_parts->index->refresh();
    changed_on_disk({});
}

void Workspace::window_went_away() {
    if (!settings::current().save_on_leave) return;
    std::vector<TextFile*> files;
    for (TextFile* file : m_files->texts()) {
        // Nobody is looking, so nothing here may lead to a question, and what
        // could not be saved a moment ago is not tried again and again.
        if (file->typed_since_try() && !file->path().empty() && !file->gone()) files.push_back(file);
    }
    m_saver.save_all(files);
}

// ── The last time ──────────────────────────────────────────────────────────

Session Workspace::session() {
    Session out;
    const Tab* current = m_files->tabs().current();
    for (const Tab& tab : m_files->tabs().all()) {
        if (tab.kind != TabKind::file || tab.path.empty()) continue;
        if (&tab == current) out.shown = static_cast<int>(out.tabs.size());
        TextFile* file = tab.page ? tab.page->text_file() : nullptr;
        out.tabs.push_back({tab.path, tab.guest, file ? file->view().selection() : tab.at, file ? file->view().first_line() : tab.top});
    }
    out.layout = m_layout;
    out.lately = m_lately;
    out.run = m_run;
    return out;
}

void Workspace::restore(Session session) {
    if (session.layout) m_layout = *session.layout;
    m_run = std::move(session.run);
    std::vector<Tab> tabs;
    for (SessionTab& tab : session.tabs) {
        Tab out;
        out.path = std::move(tab.path);
        out.guest = tab.guest;
        out.at = tab.at;
        out.top = tab.top;
        tabs.push_back(std::move(out));
    }
    m_files->restore(std::move(tabs), session.shown);
    m_lately = std::move(session.lately);
}

void Workspace::choose_run(RunChoice choice) {
    m_run = std::move(choice);
    tabs_changed();
}

void Workspace::remember() {
    settings::remembered().side_width = m_layout.side_width;
    settings::remembered().panel_height = m_layout.terminal_height;
    if (m_session) m_session->write_and_wait();
}

void Workspace::bring_back(std::vector<Note> notes, std::vector<std::unique_ptr<NoteFolder>> left_behind) {
    for (Note& note : notes) {
        m_files->bring_back(note.path, note.title, {{std::move(note.text), note.format, false}, note.stamp});
        if (TextFile* file = m_files->current_text()) keep_note(*file);
    }
    m_recovery.take_over(std::move(left_behind));
}

// ── Changes that come from other parts ─────────────────────────────────────

bool Workspace::edit_open_file(const lsp::FileEdit& edit) {
    TextFile* file = m_files->text_of(edit.path);
    if (!file) return false;
    file->view().apply(edit.edits);
    return true;
}

bool Workspace::edit_files(const std::vector<lsp::FileEdit>& edits) {
    std::vector<lsp::FileEdit> closed;
    for (const lsp::FileEdit& edit : edits) {
        if (!edit_open_file(edit)) closed.push_back(edit);
    }
    if (closed.empty()) return true;
    platform::in_background([closed = std::move(closed)] { return edit_on_disk(closed); },
                            m_lifetime.guard([this](const EditedFiles& done) {
                                if (!done.failed.empty()) look::say("Could not change " + listed(done.failed), true);
                                else look::say("Also changed " + files_in_words(done.changed) + " on disk");
                                changed_on_disk({});
                            }));
    return true;
}

} // namespace guoi::window
