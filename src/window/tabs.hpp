// The row of tabs, as data: which ones there are, in which order, and which
// one is shown. Knows nothing about files or the screen.
#pragma once

#include "text/text.hpp"
#include "window/page.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace guoi::window {

enum class TabKind {
    file,
    difference, // since the last commit
    comparison, // what is on disk and what is here
    settings
};

struct Tab {
    int id = 0;
    TabKind kind = TabKind::file;
    std::string path;           // full; empty for a new text and for the settings
    std::string title;          // for those without a path
    bool guest = false;         // looked at, not worked on: the next guest takes its place
    std::shared_ptr<Page> page; // nothing until somebody looks at it
    text::Range at;             // where to start when that happens
    int top = -1;               // the first line on screen then; -1: wherever `at` is
};

struct TabName {
    std::string name;   // "orders.py"
    std::string folder; // "shop", only when another tab has the same name
};

class Tabs {
public:
    [[nodiscard]] const std::vector<Tab>& all() const { return m_tabs; }
    [[nodiscard]] Tab* current() { return find(m_current); }
    [[nodiscard]] Tab* find(int id);
    [[nodiscard]] Tab* find(TabKind kind, const std::string& path);

    // Puts it to the right of the current one. A guest takes the place of the
    // guest that was there. Returns its number.
    int add(Tab tab);
    void show(int id);
    void keep(int id); // no longer a guest
    // Shows the one used before it when it was the current one.
    void close(int id);
    void move(int id, int place);
    // The next one to the right (1) or to the left (-1), round and round.
    void step(int by);

    // The file that was closed last and is not open again.
    [[nodiscard]] std::optional<Tab> closed_last();

    // One name per tab, in the same order.
    [[nodiscard]] std::vector<TabName> names() const;

private:
    std::vector<Tab> m_tabs;
    std::vector<int> m_used; // the current one is last
    std::vector<Tab> m_closed;
    int m_current = 0;
    int m_next = 1;
};

} // namespace guoi::window
