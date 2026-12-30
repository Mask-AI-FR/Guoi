#include "window/workspace.hpp"

#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "settings/settings.hpp"
#include "window/other_pages.hpp"

#include <algorithm>
#include <utility>

namespace guoi::window {

namespace {

constexpr std::size_t kLatelyKept = 60;

} // namespace

Workspace::Workspace(std::string folder, const std::string& start, Hooks hooks)
    : m_hooks(std::move(hooks)), m_recovery(platform::state_folder() / "unsaved", look::say), m_saver(saver_hooks()) {
    m_layout.side = !folder.empty();
    m_layout.side_width = settings::remembered().side_width;
    m_layout.terminal_height = settings::remembered().panel_height;
    if (!folder.empty()) {
        m_session = std::make_unique<SessionKeeper>(session_file(platform::state_folder(), folder), [this] { return session(); });
    }
    m_parts = std::make_unique<FolderParts>(std::move(folder), start, folder_hooks());
    m_files = std::make_unique<OpenFiles>(*m_parts->servers, file_hooks(), text_hooks());
    m_closing = std::make_unique<Closing>(*m_files, m_saver, look::ask);
    m_disk = std::make_unique<DiskWatch>(disk_hooks());
    apply_settings();
}

Workspace::~Workspace() = default;

// ── What the parts ask for ─────────────────────────────────────────────────

FolderHooks Workspace::folder_hooks() {
    FolderHooks out;
    out.look_at = [this](const std::string& path) { look_at(path); };
    out.open = [this](const std::string& path) { open(path); };
    out.go_to = [this](const lsp::Place& place) { go_to(place); };
    out.show_changes = [this](const std::string& path) { show_changes(path); };
    out.moved = [this](const std::string& from, const std::string& to) { m_files->moved(from, to); };
    out.deleted = [this](const std::string& path) { m_files->deleted(path); };
    out.changed_on_disk = [this](const std::vector<std::string>& paths) { changed_on_disk(paths); };
    out.unsaved_text = [this](const std::string& path) -> std::optional<text::Text> {
        TextFile* file = m_files->text_of(path);
        if (!file || !file->unsaved()) return std::nullopt;
        return file->text();
    };
    out.typed_texts = [this] { return typed_texts(); };
    out.save_texts = [this](const std::vector<std::string>& paths, Saver::Then then) { save_texts(paths, std::move(then)); };
    out.edit_open_file = [this](const lsp::FileEdit& edit) { return edit_open_file(edit); };
    out.edit_files = [this](const std::vector<lsp::FileEdit>& edits) { return edit_files(edits); };
    out.problems_changed = [this](const std::string& path) { show_problems(path); };
    out.show_terminal = [this](bool shown) { show_terminal(shown); };
    out.ran = m_hooks.ran;
    return out;
}

TextFile::Hooks Workspace::text_hooks() {
    TextFile::Hooks out;
    out.moved = [] { platform::repaint(); };
    out.open = [this](const lsp::Place& place) { go_to(place); };
    out.choose = m_hooks.choose;
    out.apply = [this](const std::vector<lsp::FileEdit>& edits) { return edit_files(edits); };
    out.menu = m_hooks.code_menu;
    out.zoom = m_hooks.zoom;
    return out;
}

OpenFiles::Hooks Workspace::file_hooks() {
    return {.changed = [this] { tabs_changed(); },
            .shown = [this] { another_tab(); },
            .typed = [this](TextFile& file) {
                keep_note(file);
                m_invitation.typed(*m_parts->servers, file);
            },
            .closing = [this](TextFile& file) { m_recovery.forget(file.number()); },
            .ask = look::ask,
            .say = look::say};
}

// ── Going places ───────────────────────────────────────────────────────────

Spot Workspace::here() {
    TextFile* file = m_files->current_text();
    return file ? Spot{file->path(), file->view().caret()} : Spot{};
}

void Workspace::look_at(const std::string& path) {
    m_trail.leave(here());
    // The second click on the same file: it is the one to work on.
    const Tab* tab = m_files->tabs().current();
    const bool again = tab && tab->guest && tab->path == path;
    m_files->open(path, {.guest = !again, .focus = again});
}

void Workspace::open(const std::string& path) {
    m_trail.leave(here());
    m_files->open(path);
}

void Workspace::keep(int tab) {
    m_files->tabs().keep(tab);
    tabs_changed();
}

void Workspace::move_tab(int tab, int place) {
    m_files->tabs().move(tab, place);
    tabs_changed();
}

void Workspace::show_changes(const std::string& path) {
    // The list asks for each file somebody walks to with the arrow keys, and
    // keeps the keyboard. Asked again for the one on screen: go into it.
    const Tab* shown = m_files->tabs().current();
    if (const Tab* open = m_files->tabs().find(TabKind::difference, path)) return m_files->show(open->id, open == shown);
    const auto repository = m_parts->repositories->of(path);
    if (!repository) return;
    const auto open_line = [this](const std::string& file, int line) { go_to({file, {{line, 0}, {line, 0}}}); };
    Tab tab;
    tab.kind = TabKind::difference;
    tab.path = path;
    // Going through a list of changed files leaves one tab, not twenty.
    tab.guest = true;
    tab.page = std::make_shared<DifferencePage>(std::make_unique<git::DiffView>(repository, path, open_line));
    m_trail.leave(here());
    m_files->put(std::move(tab), false);
}

void Workspace::compare(TextFile& file) {
    const std::string path = file.path();
    platform::in_background([path] { return read_content(path, platform::kLargestFile); }, m_lifetime.guard([this, path](Content content) {
        TextFile* open = m_files->text_of(path);
        auto* disk = std::get_if<TextContent>(&content);
        if (!open) return;
        if (!disk) return look::say("What is on disk now is no text any more", true);
        if (const Tab* before = m_files->tabs().find(TabKind::comparison, path)) m_files->close(before->id);
        Tab tab;
        tab.kind = TabKind::comparison;
        tab.path = path;
        git::Versions versions{.before = std::move(disk->loaded.text), .now = open->text()};
        tab.page = std::make_shared<DifferencePage>(std::make_unique<git::DiffView>(path, std::move(versions), "On disk", "Here"));
        m_files->put(std::move(tab));
    }));
}

void Workspace::go_to(const lsp::Place& place) {
    m_trail.leave(here());
    m_files->open(place.path, {.at = place.range});
}

void Workspace::go_to_spot(const Spot& spot) { m_files->open(spot.path, {.at = text::Range{spot.at, spot.at}}); }

void Workspace::go_back() {
    if (const auto spot = m_trail.back(here())) go_to_spot(*spot);
}

void Workspace::go_forward() {
    if (const auto spot = m_trail.forward(here())) go_to_spot(*spot);
}

// Another file is on screen: the tree, Git and the marks follow it.
void Workspace::another_tab() {
    const Tab* tab = m_files->tabs().current();
    if (m_parts->changes) m_parts->changes->set_shown(tab && tab->kind == TabKind::difference ? tab->path : std::string());
    if (!tab || tab->path.empty()) return;
    if (tab->kind == TabKind::file) {
        if (m_parts->index) m_parts->index->opened(tab->path);
        // Nobody watches a file outside the folder, such as the settings.
        m_disk->look({tab->path});
        std::erase(m_lately, tab->path);
        m_lately.insert(m_lately.begin(), tab->path);
        if (m_lately.size() > kLatelyKept) m_lately.pop_back();
    }
    if (m_parts->index) {
        if (const auto repository = m_parts->repositories->of(tab->path)) m_parts->repositories->choose(repository->root());
        m_parts->files->show(tab->path);
    }
    show_problems(tab->path);
}

// ── Around the code ────────────────────────────────────────────────────────

void Workspace::show_side(SideView view) {
    m_layout.view = view;
    m_layout.side = true;
    tabs_changed();
}

void Workspace::show_terminal(bool shown) {
    m_layout.terminal = shown;
    if (shown) m_parts->terminals->focus();
    else if (Page* page = m_files->current_page()) page->focus();
    tabs_changed();
}

void Workspace::apply_settings() {
    const settings::Settings& now = settings::current();
    m_parts->servers->set_enabled(now.smart_help);
    m_parts->terminals->set_font_size(now.terminal_size);
    for (const Tab& tab : m_files->tabs().all()) {
        if (tab.page) tab.page->apply_settings();
    }
}

void Workspace::show_problems(const std::string& path) {
    if (TextFile* file = m_files->text_of(path)) {
        const auto& problems = m_parts->servers->problems();
        const auto found = problems.find(path);
        file->view().set_marks(found == problems.end() ? std::vector<editor::Mark>{} : found->second);
    }
    platform::repaint();
}

} // namespace guoi::window
