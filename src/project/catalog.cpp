#include "project/catalog.hpp"

#include "project/order.hpp"
#include "text/columns.hpp"

#include <algorithm>
#include <iterator>
#include <unordered_set>
#include <utility>

namespace guoi::project {

std::string_view Catalog::Folder::name(std::size_t number) const {
    const std::size_t start = number == 0 ? 0 : ends[number - 1];
    return std::string_view(names).substr(start, ends[number] - start);
}

Catalog::Catalog(std::string root) : m_root(std::move(root)) {
    if (!m_root.ends_with('/')) m_root += '/';
}

std::string Catalog::from_root(const std::string& path) const {
    if (path.size() <= m_root.size()) return {};
    return path.substr(m_root.size()) + "/";
}

std::uint64_t Catalog::letters_of(std::string_view text) {
    std::uint64_t letters = 0;
    for (std::size_t at = 0; at < text.size();) {
        const text::Decoded one = text::decode(text, at);
        at += static_cast<std::size_t>(one.bytes);
        const char32_t letter = fold(one.codepoint);
        if (letter >= 'a' && letter <= 'z') letters |= 1ull << (letter - 'a');
        else if (letter >= '0' && letter <= '9') letters |= 1ull << (26 + letter - '0');
        else if (letter != 0) letters |= 1ull << (36 + letter % 28);
    }
    return letters;
}

bool Catalog::TreeOrder::operator()(const std::string& a, const std::string& b) const {
    std::size_t at = 0;
    while (true) {
        if (at == a.size() || at == b.size()) return at != a.size(); // the deeper one first
        const std::size_t left = a.find('/', at), right = b.find('/', at);
        const std::string_view first = std::string_view(a).substr(at, left - at);
        const std::string_view second = std::string_view(b).substr(at, right - at);
        if (first != second) return comes_before(first, second);
        at = left + 1;
    }
}

std::vector<std::string> Catalog::put(const std::string& path, const Listing& listing, std::uint64_t ticket) {
    auto folder = std::make_shared<Folder>();
    folder->path = from_root(path);
    folder->path_letters = letters_of(folder->path);
    for (const Entry& entry : listing.entries) {
        if (entry.ignored || entry.special) continue;
        if (entry.folder) {
            folder->inside.push_back(entry.path);
            continue;
        }
        if (entry.link) folder->links.push_back(static_cast<std::uint32_t>(folder->ends.size()));
        folder->names += entry.name;
        folder->ends.push_back(static_cast<std::uint32_t>(folder->names.size()));
        folder->letters.push_back(letters_of(entry.name));
    }
    folder->names.shrink_to_fit();
    folder->ends.shrink_to_fit();
    folder->letters.shrink_to_fit();

    std::vector<std::string> gone;
    const std::unordered_set<std::string_view> inside(folder->inside.begin(), folder->inside.end());
    const std::lock_guard lock(m_mutex);
    if (!still_there(folder->path, path)) return gone;
    Kept& kept = m_folders[folder->path];
    if (ticket < kept.ticket) return gone;
    if (kept.folder) {
        for (const std::string& old : kept.folder->inside) {
            if (!inside.contains(old)) gone.push_back(old);
        }
    }
    kept = {std::move(folder), ticket};
    m_now = nullptr;
    return gone;
}

bool Catalog::still_there(const std::string& key, const std::string& path) const {
    if (key.empty()) return true;
    const std::size_t slash = key.rfind('/', key.size() - 2);
    const auto parent = m_folders.find(slash == std::string::npos ? std::string() : key.substr(0, slash + 1));
    if (parent == m_folders.end()) return false;
    const auto name_of = [](std::string_view full) { return full.substr(full.rfind('/') + 1); };
    const std::vector<std::string>& inside = parent->second.folder->inside;
    const auto place = std::lower_bound(inside.begin(), inside.end(), path, [&](const std::string& a, const std::string& b) {
        return comes_before(name_of(a), name_of(b));
    });
    return place != inside.end() && *place == path;
}

std::pair<Catalog::Map::iterator, Catalog::Map::iterator> Catalog::below(const std::string& key) {
    const auto end = m_folders.upper_bound(key);
    auto first = end;
    while (first != m_folders.begin() && std::prev(first)->first.starts_with(key)) --first;
    return {first, end};
}

void Catalog::drop(const std::string& path) {
    const std::lock_guard lock(m_mutex);
    const auto [first, end] = below(from_root(path));
    m_folders.erase(first, end);
    m_now = nullptr;
}

void Catalog::drop_older(const std::string& path, std::uint64_t ticket) {
    const std::lock_guard lock(m_mutex);
    const auto [first, end] = below(from_root(path));
    for (auto one = first; one != end;) one = one->second.ticket < ticket ? m_folders.erase(one) : std::next(one);
    m_now = nullptr;
}

bool Catalog::knows(const std::string& path) const {
    const std::lock_guard lock(m_mutex);
    return m_folders.contains(from_root(path));
}

std::shared_ptr<const Catalog::Folder> Catalog::folder(const std::string& path) const {
    const std::lock_guard lock(m_mutex);
    const auto found = m_folders.find(from_root(path));
    return found == m_folders.end() ? nullptr : found->second.folder;
}

std::shared_ptr<const Catalog::Folders> Catalog::now() const {
    const std::lock_guard lock(m_mutex);
    if (!m_now) {
        auto all = std::make_shared<Folders>();
        all->reserve(m_folders.size());
        for (const auto& [path, kept] : m_folders) all->push_back(kept.folder);
        m_now = std::move(all);
    }
    return m_now;
}

std::vector<std::string> all_files(const Catalog::Folders& folders, const std::string& root) {
    std::vector<std::string> out;
    std::size_t count = 0;
    for (const auto& folder : folders) count += folder->count();
    out.reserve(count);
    const std::string top = root == "/" ? root : root + "/";
    const std::string real_top = real_path(root);
    for (const auto& folder : folders) {
        for (std::size_t i = 0; i < folder->count(); ++i) {
            std::string path = top + folder->path;
            path += folder->name(i);
            const bool link = std::binary_search(folder->links.begin(), folder->links.end(), i);
            if (!link || !is_inside(real_path(path), real_top)) out.push_back(std::move(path));
        }
    }
    return out;
}

} // namespace guoi::project
