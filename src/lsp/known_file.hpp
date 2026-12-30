// What a server knows about one open file, and the messages that keep it up to
// date while somebody types.
#pragma once

#include "json/json.hpp"
#include "lsp/abilities.hpp"
#include "lsp/positions.hpp"
#include "text/text.hpp"

#include <deque>
#include <optional>
#include <string>
#include <vector>

namespace guoi::lsp {

// The changes as the standard wants them: each speaks about the text the one
// before it left. A whole new text when they are many or do not add up.
[[nodiscard]] json::Value small_edits(const text::Text& before, const text::Text& now, const std::vector<text::Change>& changes, Units units);

class KnownFile {
public:
    KnownFile(std::string path, std::string language, text::Text text) : m_path(std::move(path)), m_language(std::move(language)), m_text(std::move(text)) {}

    [[nodiscard]] const text::Text& text() const { return m_text; }
    [[nodiscard]] int version() const { return m_version; }

    [[nodiscard]] json::Value opening() const; // textDocument/didOpen
    // Remembers the change. Returns what to send now: nothing when the server
    // wants whole texts, which wait until somebody asks something (see waiting()).
    [[nodiscard]] std::optional<json::Value> change(const text::Text& now, const std::vector<text::Change>& changes, const Abilities& abilities);
    // The whole text, when the server has an older one.
    [[nodiscard]] std::optional<json::Value> waiting();

    // Problems a server found in an older version, moved to where their words
    // are now. Free to call from any thread on a copy.
    struct Past {
        text::Text then;
        std::vector<text::Change> since;
    };
    [[nodiscard]] Past past(std::optional<int> version) const;

private:
    struct Step {
        int version = 0; // of the text before it
        text::Text before;
        std::vector<text::Change> changes;
    };
    [[nodiscard]] json::Value changed(json::Value edits) const;

    std::string m_path;
    std::string m_language;
    text::Text m_text;
    int m_version = 1;
    bool m_behind = false; // the server has an older text
    std::deque<Step> m_steps;
};

[[nodiscard]] text::Range moved(text::Range range, const KnownFile::Past& past, const text::Text& now);

} // namespace guoi::lsp
