// What the find bar looks for, and where it is in the text. After an edit the
// places move along at once; a new search corrects them a moment later.
#pragma once

#include "editor/document.hpp"
#include "editor/found.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace guoi::editor {

struct Pane;

class Finding {
public:
    Finding() = default;
    ~Finding();
    Finding(const Finding&) = delete;
    Finding& operator=(const Finding&) = delete;

    [[nodiscard]] const text::SearchFor& wanted() const { return m_wanted; }
    void look_for(text::SearchFor wanted);

    [[nodiscard]] const Places& places() const { return m_places; }
    // They belong to the text and the words of now.
    [[nodiscard]] bool ready() const { return m_ready; }
    // The place that is just what the cursor has selected.
    [[nodiscard]] std::optional<std::size_t> at(const Cursor& cursor) const;
    // A search has been going on for so long that the user should know.
    [[nodiscard]] bool takes_long() const;

    // Starts a search when the places do not belong to the text of now. A short
    // text is done when it returns.
    void refresh(Pane& pane);
    // Runs `then` when they do: at once, or after the search. Only the last
    // wish counts: who presses Enter five times is not taken five places on
    // when the search ends.
    void when_ready(Pane& pane, std::function<void(Pane&)> then);
    void follow(const std::vector<text::Change>& changes);

private:
    void outdated();
    void take(Pane& pane, Places places);
    void came(Pane& pane, std::uint64_t version, Places places);

    text::SearchFor m_wanted;
    Places m_places;
    bool m_ready = true;
    std::uint64_t m_version = 0; // goes up when the words or the text change
    std::function<void(Pane&)> m_then;
    Stop m_running; // of the search on the helper thread
    double m_since = 0;
};

} // namespace guoi::editor
