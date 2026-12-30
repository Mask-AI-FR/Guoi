// Notices when somebody else changes, deletes or brings back an open file. A
// text nobody touched here is taken in; a touched one is never replaced.
#pragma once

#include "window/content.hpp"
#include "window/lifetime.hpp"
#include "window/text_file.hpp"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace guoi::window {

class DiskWatch {
public:
    struct Hooks {
        std::function<std::vector<TextFile*>()> texts;
        std::function<TextFile*(const std::string& path)> text_of;
        std::function<void(std::string words, bool problem)> say;
        std::function<void()> changed; // a tab looks different now
        std::function<void(TextFile&)> only_copy; // the text here became one, or is one no longer
    };
    explicit DiskWatch(Hooks hooks) : m_hooks(std::move(hooks)) {}

    // Looks at the open ones of these files; an empty list means all of them.
    void look(const std::vector<std::string>& paths = {});

private:
    struct Known {
        std::string path;
        std::uint64_t stamp = 0;
        text::Text text;
        bool gone = false;
    };
    struct News {
        Known known;
        std::uint64_t stamp = 0;
        bool same_text = false; // as here: written by somebody, but nothing new
        Content content;
    };
    [[nodiscard]] static std::vector<News> compare(const std::vector<Known>& all); // blocks
    // Saved or read again since the disk was asked: what it said is old.
    [[nodiscard]] static bool is_old(const Known& known, const TextFile& file);
    void ask_disk(std::vector<Known> known, bool second_look);
    void hear(const News& news, bool second_look);
    void take_news(TextFile& file, const News& news, bool second_look);

    Hooks m_hooks;
    std::map<std::string, std::uint64_t> m_told; // so each change is told once
    Lifetime m_lifetime;
};

} // namespace guoi::window
