#include "project/tree.hpp"

#include "project/listing.hpp"

#include <algorithm>
#include <map>
#include <utility>

namespace guoi::project {

namespace {

std::shared_ptr<std::set<std::string>> open_folders_of(const std::string& project) {
    static std::map<std::string, std::shared_ptr<std::set<std::string>>> remembered;
    std::shared_ptr<std::set<std::string>>& folders = remembered[project];
    if (!folders) folders = std::make_shared<std::set<std::string>>();
    return folders;
}

} // namespace

Tree::Tree(Index& index) : m_index(index), m_open(open_folders_of(index.root())) {}

const std::vector<Tree::Row>& Tree::rows() {
    if (!stale()) return m_rows;
    m_changed = false;
    m_read_version = m_index.version();
    m_rows.clear();
    m_listings.clear();
    add_folder(m_index.root(), 0);
    return m_rows;
}

// Goes as deep as somebody opened folders, one step at a time.
void Tree::add_folder(const std::string& folder, int depth) {
    m_listings.push_back(m_index.listing(folder));
    const std::vector<Entry>& entries = *m_listings.back();
    for (const Entry& entry : entries) {
        const bool open = entry.folder && is_open(entry.path);
        m_rows.push_back({&entry, depth, open, Row::Note::none, {}});
        if (open) add_folder(entry.path, depth + 1);
    }
    if (!m_index.trouble(folder).empty()) m_rows.push_back({nullptr, depth, false, Row::Note::trouble, folder});
    else if (entries.empty() && m_index.ready(folder)) m_rows.push_back({nullptr, depth, false, Row::Note::empty, folder});
}

void Tree::set_open(const std::string& folder, bool open) {
    if (open == is_open(folder)) return;
    if (open) m_open->insert(folder);
    else m_open->erase(folder);
    m_changed = true;
}

void Tree::open_above(const std::string& path) {
    if (!is_inside(path, m_index.root())) return;
    for (std::string folder = parent_of(path); folder.size() > m_index.root().size(); folder = parent_of(folder)) set_open(folder, true);
}

void Tree::moved(const std::string& from, const std::string& to) {
    std::vector<std::string> open;
    for (const std::string& folder : *m_open) {
        if (is_inside(folder, from)) open.push_back(folder);
    }
    for (const std::string& folder : open) {
        m_open->erase(folder);
        m_open->insert(to + folder.substr(from.size()));
    }
    m_changed = true;
}

std::optional<std::size_t> Tree::place_of(const std::string& path) {
    const auto found = std::find_if(rows().begin(), rows().end(), [&](const Row& row) { return row.entry && row.entry->path == path; });
    if (found == m_rows.end()) return std::nullopt;
    return static_cast<std::size_t>(found - m_rows.begin());
}

} // namespace guoi::project
