#include "window/disk_watch.hpp"

#include "platform/files.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <filesystem>
#include <utility>
#include <variant>

namespace guoi::window {

namespace {

// Many programs save by deleting a file and making it again.
constexpr float kMayComeBack = 0.6f;

} // namespace

void DiskWatch::look(const std::vector<std::string>& paths) {
    std::vector<Known> known;
    for (const TextFile* file : m_hooks.texts()) {
        if (file->path().empty() || file->writing()) continue;
        if (!paths.empty() && std::ranges::find(paths, file->path()) == paths.end()) continue;
        known.push_back({file->path(), file->stamp(), file->text(), file->gone()});
    }
    if (!known.empty()) ask_disk(std::move(known), false);
}

std::vector<DiskWatch::News> DiskWatch::compare(const std::vector<Known>& all) {
    std::vector<News> out;
    for (const Known& known : all) {
        const std::uint64_t stamp = platform::stamp(known.path);
        if (stamp == known.stamp && !known.gone) continue;
        if (stamp == 0 && known.gone) continue;
        News news{known, stamp, false, NoContent{}};
        if (stamp != 0) {
            news.content = read_content(known.path);
            const auto* text = std::get_if<TextContent>(&news.content);
            news.same_text = text && text->loaded.text.size() == known.text.size() && text->loaded.text.str() == known.text.str();
        }
        out.push_back(std::move(news));
    }
    return out;
}

void DiskWatch::ask_disk(std::vector<Known> known, bool second_look) {
    platform::in_background([known = std::move(known)] { return compare(known); },
                            m_lifetime.guard([this, second_look](const std::vector<News>& all) {
                                for (const News& news : all) hear(news, second_look);
                                if (!all.empty()) m_hooks.changed();
                            }));
}

bool DiskWatch::is_old(const Known& known, const TextFile& file) {
    return file.writing() || file.stamp() != known.stamp || file.gone() != known.gone;
}

void DiskWatch::hear(const News& news, bool second_look) {
    TextFile* file = m_hooks.text_of(news.known.path);
    if (!file || is_old(news.known, *file)) return;
    const bool was_unsaved = file->unsaved();
    take_news(*file, news, second_look);
    if (file->unsaved() != was_unsaved) m_hooks.only_copy(*file);
}

void DiskWatch::take_news(TextFile& file, const News& news, bool second_look) {
    if (news.stamp == 0) {
        if (second_look) return file.set_gone(true);
        const auto again = m_lifetime.guard([this, known = news.known] { ask_disk({known}, true); });
        return platform::after(kMayComeBack, again);
    }
    const auto* content = std::get_if<TextContent>(&news.content);
    if (!content) return; // no text any more, or not readable: what is here stays
    if (news.same_text && file.text().same_copy(news.known.text)) {
        // Only its line endings or its encoding may be new. The next save keeps them.
        file.set_format(content->loaded.format);
        file.begin_write();
        return file.wrote(news.stamp);
    }
    if (!file.touched()) return file.take_in(*content);
    file.set_gone(false);
    // The old stamp stays, so saving finds the difference and asks.
    if (std::exchange(m_told[news.known.path], news.stamp) == news.stamp) return;
    const std::string name = std::filesystem::path(news.known.path).filename().string();
    m_hooks.say(name + " changed on disk. Saving will ask which text to keep.", false);
}

} // namespace guoi::window
