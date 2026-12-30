#include "window/closing.hpp"

#include <algorithm>
#include <utility>

namespace guoi::window {

namespace {

constexpr std::size_t kNamesShown = 6;

} // namespace

std::string listed(const std::vector<std::string>& names) {
    std::string out;
    const std::size_t shown = std::min(names.size(), kNamesShown);
    const std::size_t hidden = names.size() - shown;
    for (std::size_t i = 0; i < shown; ++i) {
        const bool last = i + 1 == shown && hidden == 0;
        if (i > 0) out += last ? " and " : ", ";
        out += names[i];
    }
    return hidden == 0 ? out : out + " and " + std::to_string(hidden) + " more";
}

void Closing::close(const std::vector<int>& tabs) {
    std::vector<TextFile*> unsaved;
    for (const int id : tabs) {
        const Tab* tab = m_files.tabs().find(id);
        TextFile* file = tab && tab->page ? tab->page->text_file() : nullptr;
        // A new text without a word in it is nothing anybody would miss.
        if (file && file->unsaved() && !(file->path().empty() && file->text().size() == 0)) unsaved.push_back(file);
    }
    const auto let_go = [this, tabs] {
        for (const int id : tabs) m_files.close(id);
    };
    if (unsaved.empty()) return let_go();
    // After saving everything is looked at again: words may have come meanwhile.
    const auto again = [this, tabs] { close(tabs); };
    if (!waits(unsaved, again)) ask(unsaved, again, let_go);
}

void Closing::leave(const std::function<void()>& then) {
    std::vector<TextFile*> unsaved;
    for (TextFile* file : m_files.texts()) {
        if (file->unsaved() && !(file->path().empty() && file->text().size() == 0)) unsaved.push_back(file);
    }
    if (unsaved.empty()) return then();
    const auto again = [this, then] { leave(then); };
    if (!waits(unsaved, again)) ask(unsaved, again, then);
}

// Ctrl+S with Ctrl+W right behind it: the words are on their way to the disk,
// and a question about them would be out of date before it is read. Whoever
// closes a second time, because a slow disk takes long, is asked after all.
bool Closing::waits(const std::vector<TextFile*>& unsaved, const std::function<void()>& again) {
    const auto on_its_way = [](const TextFile* file) { return file->writing() && !file->typed_since_try(); };
    if (std::exchange(m_waits, false) || !std::ranges::all_of(unsaved, on_its_way)) return false;
    m_waits = true;
    m_saver.when_written(*unsaved.front(), m_lifetime.guard([this, again](bool saved) {
        if (std::exchange(m_waits, false) && saved) again();
    }));
    return true;
}

void Closing::ask(const std::vector<TextFile*>& unsaved, const std::function<void()>& again, const std::function<void()>& give_up) {
    std::vector<std::string> names;
    const std::vector<TabName> all = m_files.tabs().names();
    for (std::size_t i = 0; i < all.size(); ++i) {
        const Tab& tab = m_files.tabs().all()[i];
        if (tab.page && std::ranges::find(unsaved, tab.page->text_file()) != unsaved.end()) names.push_back(all[i].name);
    }
    look::Question question;
    question.title = unsaved.size() == 1 ? "Save " + names.front() + "?" : "Save " + std::to_string(unsaved.size()) + " files?";
    question.body = unsaved.size() == 1 ? "What you changed is lost if you do not save it."
                                        : listed(names) + " have changes that are lost if you do not save them.";
    std::vector<std::weak_ptr<TextFile>> weak;
    for (TextFile* file : unsaved) weak.push_back(file->weak_from_this());
    const auto save = m_lifetime.guard([this, weak, again] {
        std::vector<TextFile*> files;
        for (const auto& one : weak) {
            if (const auto file = one.lock()) files.push_back(file.get());
        }
        m_saver.save_all(files, [again](bool saved) {
            if (saved) again();
        });
    });
    question.answers = {{.words = "Save", .main = true, .click = save},
                        {.words = "Do not save", .click = m_lifetime.guard([give_up] { give_up(); })},
                        {.words = "Cancel"}};
    m_ask(std::move(question));
}

} // namespace guoi::window
