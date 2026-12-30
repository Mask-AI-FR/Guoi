#include "window/open_files.hpp"

#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "window/picture_page.hpp"
#include "window/still_pages.hpp"

#include <filesystem>
#include <utility>

namespace guoi::window {

namespace {

// Most files are there before anybody could read "Opening".
constexpr float kPatience = 0.25f;

std::string name_of(const std::string& path) { return std::filesystem::path(path).filename().string(); }

// What a tab says when its words belonged to a file that has others now.
std::string another_text_of(const std::string& path) { return name_of(path) + ", another text"; }

bool lies_in(const std::string& path, const std::string& folder) {
    return path.size() > folder.size() && path.starts_with(folder) && path[folder.size()] == '/';
}

} // namespace

OpenFiles::OpenFiles(lsp::Servers& servers, Hooks hooks, TextFile::Hooks text_hooks)
    : m_servers(servers), m_hooks(std::move(hooks)), m_text_hooks(std::move(text_hooks)) {
    m_text_hooks.changed = [this](TextFile& file) { typed(file); };
}

Page* OpenFiles::current_page() {
    Tab* tab = m_tabs.current();
    return tab ? tab->page.get() : nullptr;
}

TextFile* OpenFiles::current_text() {
    Page* page = current_page();
    return page ? page->text_file() : nullptr;
}

TextFile* OpenFiles::text_of(const std::string& path) {
    Tab* tab = m_tabs.find(TabKind::file, path);
    return tab && tab->page ? tab->page->text_file() : nullptr;
}

std::vector<TextFile*> OpenFiles::texts() {
    std::vector<TextFile*> out;
    for (const Tab& tab : m_tabs.all()) {
        if (TextFile* file = tab.page ? tab.page->text_file() : nullptr) out.push_back(file);
    }
    return out;
}

void OpenFiles::open(const std::string& path, How how) {
    if (const Tab* tab = m_tabs.find(TabKind::file, path)) {
        const int id = tab->id;
        if (!how.guest) m_tabs.keep(id);
        if (tab->page && tab->page->text_file() && how.at) tab->page->text_file()->go_to(*how.at);
        else if (how.at) m_tabs.find(id)->at = *how.at;
        show(id, how.focus);
        return;
    }
    read({path, how});
}

void OpenFiles::open_new() {
    Tab tab;
    tab.title = ++m_new_texts == 1 ? "New file" : "New file " + std::to_string(m_new_texts);
    tab.page = make_text({}, {});
    put(std::move(tab));
}

int OpenFiles::put(Tab tab, bool focus) {
    const int id = add_tab(std::move(tab));
    show(id, focus);
    return id;
}

// A guest gives its place to the next one, but not when its text is the only
// copy left, because somebody deleted the file.
int OpenFiles::add_tab(Tab tab) {
    for (const Tab& one : m_tabs.all()) {
        const TextFile* file = one.guest && one.page ? one.page->text_file() : nullptr;
        if (file && file->unsaved()) m_tabs.keep(one.id);
    }
    return m_tabs.add(std::move(tab));
}

void OpenFiles::show(int id, bool focus) {
    Tab* tab = m_tabs.find(id);
    if (!tab) return;
    m_tabs.show(id);
    if (tab->page) {
        if (focus) tab->page->focus();
    } else {
        read({tab->path, {.focus = focus}, id});
    }
    m_hooks.shown();
    m_hooks.changed();
}

void OpenFiles::close(int id) {
    Tab* tab = m_tabs.find(id);
    if (!tab) return;
    if (TextFile* file = tab->page ? tab->page->text_file() : nullptr) {
        tab->at = file->view().selection();
        tab->top = file->view().first_line();
        m_hooks.closing(*file);
    }
    m_tabs.close(id);
    if (const Tab* now = m_tabs.current()) show(now->id);
    else m_hooks.shown();
    m_hooks.changed();
}

void OpenFiles::reopen() {
    std::optional<Tab> tab = m_tabs.closed_last();
    if (!tab) return;
    tab->page = nullptr;
    tab->guest = false;
    put(std::move(*tab));
}

// ── Reading ────────────────────────────────────────────────────────────────

void OpenFiles::read(Request request, std::uintmax_t largest) {
    const int number = ++m_requests;
    platform::in_background([path = request.path, largest] { return read_content(path, largest); },
                            m_lifetime.guard([this, number](Content content) { arrived(number, std::move(content)); }));
    m_reading.emplace(number, std::move(request));
    platform::after(kPatience, m_lifetime.guard([this, number] { still_reading(number); }));
}

// A big file or a slow disk. The tab comes now, so everybody sees that the
// click did something.
void OpenFiles::still_reading(int number) {
    const auto found = m_reading.find(number);
    if (found == m_reading.end()) return;
    Request& request = found->second;
    // A double click asks twice. One tab is enough, finish() finds it.
    if (request.tab == 0 && m_tabs.find(TabKind::file, request.path)) return;
    auto page = std::make_shared<WaitingPage>(name_of(request.path));
    if (Tab* waiting = m_tabs.find(request.tab)) {
        waiting->page = std::move(page);
    } else {
        Tab tab;
        tab.path = request.path;
        tab.guest = request.how.guest;
        tab.page = std::move(page);
        request.tab = add_tab(std::move(tab));
        m_hooks.shown();
    }
    m_hooks.changed();
}

void OpenFiles::arrived(int number, Content content) {
    const auto found = m_reading.find(number);
    if (found == m_reading.end()) return;
    const Request request = std::move(found->second);
    m_reading.erase(found);
    if (request.tab != 0 && !m_tabs.find(request.tab)) return; // closed while it was read
    if (const auto* big = std::get_if<BigContent>(&content)) return ask_about_size(request, big->size);
    if (const auto* nothing = std::get_if<NoContent>(&content)) {
        if (!request.how.make || !nothing->free) return give_up(request, nothing->reason);
        content = TextContent{};
    }
    finish(request, number, make_page(request.path, std::move(content)));
}

void OpenFiles::ask_about_size(Request request, std::uintmax_t size) {
    look::Question question;
    question.title = "Open " + name_of(request.path) + "?";
    question.body = "This file has " + shown_size(size) + ". Opening it takes a while and a lot of memory.";
    const auto open = m_lifetime.guard([this, request] { read(request, platform::kLargestFile); });
    question.answers = {{.words = "Open", .main = true, .click = open}, {.words = "Cancel"}};
    if (request.tab != 0) close(request.tab);
    request.tab = 0;
    m_hooks.ask(std::move(question));
}

void OpenFiles::give_up(const Request& request, const std::string& reason) {
    if (request.tab != 0) close(request.tab);
    m_hooks.say("Could not open " + name_of(request.path) + ". " + reason, true);
}

// Puts the page into the tab that waits for it, or into a new one. 0: nobody
// wants to see it any more.
int OpenFiles::tab_with(const Request& request, int number, std::shared_ptr<Page> page) {
    if (Tab* waiting = m_tabs.find(request.tab)) {
        // Asked for twice, or rescued words came first: somebody may type in them already.
        if (!waiting->page || !waiting->page->text_file()) waiting->page = std::move(page);
        return waiting->id;
    }
    if (Tab* same = m_tabs.find(TabKind::file, request.path)) { // asked for twice before it was there
        if (!request.how.guest) m_tabs.keep(same->id);
        if (!same->page || !same->page->text_file()) same->page = std::move(page);
        return same->id;
    }
    if (request.how.guest && number != m_requests) return 0; // somebody clicked on and looks at another file now
    Tab tab;
    tab.path = request.path;
    tab.guest = request.how.guest;
    tab.page = std::move(page);
    return add_tab(std::move(tab));
}

void OpenFiles::finish(const Request& request, int number, std::shared_ptr<Page> page) {
    const Tab* before = m_tabs.current();
    const int shown = before ? before->id : 0;
    const bool newest = number == m_requests;
    Tab* tab = m_tabs.find(tab_with(request, number, std::move(page)));
    if (!tab) return;
    if (TextFile* file = tab->page->text_file()) {
        file->go_to(request.how.at.value_or(tab->at));
        if (!request.how.at && tab->top >= 0) file->view().scroll_to_line(tab->top);
    }
    // The file asked for last is the one to look at, whatever the disk gave first.
    if (!newest && shown != 0) m_tabs.show(shown);
    else if (request.how.focus) tab->page->focus();
    m_hooks.shown();
    m_hooks.changed();
}

// ── Pages ──────────────────────────────────────────────────────────────────

std::shared_ptr<Page> OpenFiles::make_page(const std::string& path, Content content) {
    if (auto* text = std::get_if<TextContent>(&content)) return make_text(path, std::move(*text));
    if (const auto* picture = std::get_if<PictureContent>(&content)) return std::make_shared<PicturePage>(path, *picture);
    const OtherContent& other = std::get<OtherContent>(content);
    return std::make_shared<OtherPage>(path, other.kind, other.size);
}

std::shared_ptr<TextFile> OpenFiles::make_text(const std::string& path, TextContent content) {
    return std::make_shared<TextFile>(TextFile::Start{++m_numbers, path, std::move(content)}, m_servers, m_text_hooks);
}

void OpenFiles::typed(TextFile& file) {
    for (const Tab& tab : m_tabs.all()) {
        if (tab.page.get() != &file) continue;
        // Reading a new version from the disk is no reason to stay.
        if (file.unsaved()) m_tabs.keep(tab.id);
        break;
    }
    m_hooks.typed(file);
    m_hooks.changed();
}

// ── What happens to files outside ──────────────────────────────────────────

void OpenFiles::give_way(int id) {
    Tab& tab = *m_tabs.find(id);
    TextFile* file = tab.page ? tab.page->text_file() : nullptr;
    if (!file || !file->unsaved()) return close(id);
    tab.title = another_text_of(tab.path);
    tab.path.clear();
    const syntax::Language& language = file->language();
    file->set_path({});
    file->set_language(language); // until now the name said it
    file->set_gone(false);
    file->set_rescued();
    typed(*file);
}

void OpenFiles::placed(TextFile& file, const std::string& path) {
    if (const Tab* other = m_tabs.find(TabKind::file, path); other && other->page.get() != &file) give_way(other->id);
    for (const Tab& one : m_tabs.all()) {
        if (one.page.get() != &file) continue;
        Tab& tab = *m_tabs.find(one.id);
        tab.path = path;
        tab.guest = false;
        m_tabs.show(tab.id);
        break;
    }
    m_hooks.shown();
    m_hooks.changed();
}

void OpenFiles::moved(const std::string& from, const std::string& to) {
    std::vector<int> outdated;
    for (const Tab& one : m_tabs.all()) {
        if (one.path != from && !lies_in(one.path, from)) continue;
        Tab& tab = *m_tabs.find(one.id);
        tab.path = to + tab.path.substr(from.size());
        if (tab.kind != TabKind::file) outdated.push_back(tab.id);
        else if (TextFile* file = tab.page ? tab.page->text_file() : nullptr) {
            file->set_path(tab.path);
            if (file->unsaved()) m_hooks.typed(*file); // what is kept for a crash knows the new name
        } else tab.page = nullptr; // read again under the new name
    }
    for (const int id : outdated) close(id);
    if (const Tab* now = m_tabs.current(); now && !now->page) show(now->id, false);
    m_hooks.shown();
    m_hooks.changed();
}

void OpenFiles::deleted(const std::string& path) {
    std::vector<int> closing;
    for (const Tab& tab : m_tabs.all()) {
        if (tab.path != path && !lies_in(tab.path, path)) continue;
        TextFile* file = tab.page ? tab.page->text_file() : nullptr;
        if (file && file->unsaved()) file->set_gone(true);
        else closing.push_back(tab.id);
    }
    for (const int id : closing) close(id);
    m_hooks.changed();
}

// ── The last time ──────────────────────────────────────────────────────────

void OpenFiles::restore(std::vector<Tab> tabs, int shown) {
    int id = 0;
    for (std::size_t i = 0; i < tabs.size(); ++i) {
        const int added = m_tabs.add(std::move(tabs[i]));
        if (static_cast<int>(i) == shown || id == 0) id = added;
    }
    if (id != 0) show(id);
}

void OpenFiles::bring_back(const std::string& path, const std::string& title, TextContent content) {
    Tab* open = path.empty() ? nullptr : m_tabs.find(TabKind::file, path);
    if (const TextFile* there = open && open->page ? open->page->text_file() : nullptr; there && there->unsaved()) {
        // Two windows had this file, or an older text of it was left for later.
        // Both hold somebody's words, so the second one is a new text.
        if (there->text().str() == content.loaded.text.str()) return;
        return bring_back({}, another_text_of(path), std::move(content));
    }
    auto file = make_text(path, std::move(content));
    file->set_rescued();
    if (open) {
        open->page = std::move(file);
        m_tabs.keep(open->id);
        show(open->id);
        return;
    }
    Tab tab;
    tab.path = path;
    tab.title = title;
    tab.page = std::move(file);
    put(std::move(tab));
}

} // namespace guoi::window
