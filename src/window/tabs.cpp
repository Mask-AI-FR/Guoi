#include "window/tabs.hpp"

#include <algorithm>
#include <filesystem>
#include <map>

namespace guoi::window {

namespace {

constexpr std::size_t kClosedKept = 30;

// The last `count` folders above a file: "web/src".
std::string folders_above(const std::filesystem::path& path, int count) {
    std::filesystem::path out;
    std::filesystem::path folder = path.parent_path();
    for (int i = 0; i < count && folder.has_filename(); ++i) {
        out = out.empty() ? folder.filename() : folder.filename() / out;
        folder = folder.parent_path();
    }
    return out.string();
}

// The shortest folders that tell files of the same name apart.
void tell_apart(const std::vector<Tab>& tabs, const std::vector<std::size_t>& same, std::vector<TabName>& names) {
    constexpr int kDeepest = 12;
    for (int count = 1; count <= kDeepest; ++count) {
        std::map<std::string, int> seen;
        for (const std::size_t i : same) ++seen[names[i].folder = folders_above(tabs[i].path, count)];
        const bool clear = std::ranges::all_of(seen, [](const auto& entry) { return entry.second == 1; });
        if (clear) return;
    }
}

} // namespace

Tab* Tabs::find(int id) {
    const auto found = std::ranges::find(m_tabs, id, &Tab::id);
    return found == m_tabs.end() ? nullptr : &*found;
}

Tab* Tabs::find(TabKind kind, const std::string& path) {
    const auto found = std::ranges::find_if(m_tabs, [&](const Tab& tab) { return tab.kind == kind && tab.path == path; });
    return found == m_tabs.end() ? nullptr : &*found;
}

int Tabs::add(Tab tab) {
    tab.id = m_next++;
    const int id = tab.id;
    if (tab.guest) {
        const auto guest = std::ranges::find(m_tabs, true, &Tab::guest);
        if (guest != m_tabs.end()) {
            std::erase(m_used, guest->id);
            *guest = std::move(tab);
            show(id);
            return id;
        }
    }
    const auto current = std::ranges::find(m_tabs, m_current, &Tab::id);
    m_tabs.insert(current == m_tabs.end() ? current : current + 1, std::move(tab));
    show(id);
    return id;
}

void Tabs::show(int id) {
    if (!find(id)) return;
    m_current = id;
    std::erase(m_used, id);
    m_used.push_back(id);
}

void Tabs::keep(int id) {
    if (Tab* tab = find(id)) tab->guest = false;
}

void Tabs::close(int id) {
    const auto found = std::ranges::find(m_tabs, id, &Tab::id);
    if (found == m_tabs.end()) return;
    const auto place = static_cast<std::size_t>(found - m_tabs.begin());
    if (found->kind == TabKind::file && !found->path.empty()) {
        std::erase_if(m_closed, [&](const Tab& tab) { return tab.path == found->path; });
        m_closed.push_back(*found);
        m_closed.back().page = nullptr;
        if (m_closed.size() > kClosedKept) m_closed.erase(m_closed.begin());
    }
    m_tabs.erase(found);
    std::erase(m_used, id);
    if (m_current != id) return;
    // Tabs that came back with the session were never used: take a neighbour then.
    if (!m_used.empty()) m_current = m_used.back();
    else m_current = m_tabs.empty() ? 0 : m_tabs[std::min(place, m_tabs.size() - 1)].id;
}

void Tabs::move(int id, int place) {
    const auto found = std::ranges::find(m_tabs, id, &Tab::id);
    if (found == m_tabs.end()) return;
    Tab tab = std::move(*found);
    m_tabs.erase(found);
    const int last = static_cast<int>(m_tabs.size());
    m_tabs.insert(m_tabs.begin() + std::clamp(place, 0, last), std::move(tab));
}

void Tabs::step(int by) {
    const auto found = std::ranges::find(m_tabs, m_current, &Tab::id);
    if (found == m_tabs.end()) return;
    const int count = static_cast<int>(m_tabs.size());
    const int place = static_cast<int>(found - m_tabs.begin());
    show(m_tabs[static_cast<std::size_t>(((place + by) % count + count) % count)].id);
}

std::optional<Tab> Tabs::closed_last() {
    while (!m_closed.empty()) {
        Tab tab = std::move(m_closed.back());
        m_closed.pop_back();
        if (!find(tab.kind, tab.path)) return tab;
    }
    return std::nullopt;
}

std::vector<TabName> Tabs::names() const {
    std::vector<TabName> out;
    std::map<std::string, std::vector<std::size_t>> same;
    for (const Tab& tab : m_tabs) {
        std::string name = tab.path.empty() ? tab.title : std::filesystem::path(tab.path).filename().string();
        std::ranges::replace(name, '\n', ' '); // allowed in the name of a file, but a tab is one line
        if (tab.kind == TabKind::file && !tab.path.empty()) same[name].push_back(out.size());
        out.push_back({name, {}});
    }
    for (const auto& [name, places] : same) {
        if (places.size() > 1) tell_apart(m_tabs, places, out);
    }
    return out;
}

} // namespace guoi::window
