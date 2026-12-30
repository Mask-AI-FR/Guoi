#include "lsp/watched_files.hpp"

#include "lsp/uri.hpp"

#include <algorithm>

namespace guoi::lsp {

namespace {

// Servers send patterns of a few dozen signs. This keeps a wild one from
// taking all the time there is.
constexpr int kMostSteps = 20000;

struct Matcher {
    int steps = 0;

    bool matches(std::string_view pattern, std::string_view path) {
        while (!pattern.empty()) {
            if (++steps > kMostSteps) return false;
            switch (pattern.front()) {
            case '*': return star(pattern, path);
            case '{': return choice(pattern, path);
            case '[':
                if (!letter(pattern, path)) return false;
                break;
            case '?':
                if (path.empty() || path.front() == '/') return false;
                pattern.remove_prefix(1);
                path.remove_prefix(1);
                break;
            default:
                if (path.empty() || path.front() != pattern.front()) return false;
                pattern.remove_prefix(1);
                path.remove_prefix(1);
            }
        }
        return path.empty();
    }

    bool star(std::string_view pattern, std::string_view path) {
        const bool all_folders = pattern.starts_with("**");
        std::string_view rest = pattern.substr(all_folders ? 2 : 1);
        // "**/a" also means "a" itself.
        if (all_folders && rest.starts_with('/') && matches(rest.substr(1), path)) return true;
        while (true) {
            if (matches(rest, path)) return true;
            if (path.empty() || (!all_folders && path.front() == '/')) return false;
            path.remove_prefix(1);
        }
    }

    bool choice(std::string_view pattern, std::string_view path) {
        const std::size_t end = pattern.find('}');
        if (end == std::string_view::npos) return false;
        std::string_view words = pattern.substr(1, end - 1);
        while (true) {
            const std::size_t comma = std::min(words.find(','), words.size());
            // A choice has no pattern inside in anything servers send.
            if (path.starts_with(words.substr(0, comma)) && matches(pattern.substr(end + 1), path.substr(comma))) return true;
            if (comma == words.size()) return false;
            words.remove_prefix(comma + 1);
        }
    }

    static bool letter(std::string_view& pattern, std::string_view& path) {
        const std::size_t end = pattern.find(']');
        if (end == std::string_view::npos || path.empty() || path.front() == '/') return false;
        std::string_view set = pattern.substr(1, end - 1);
        const bool wanted = !set.starts_with('!');
        if (!wanted) set.remove_prefix(1);
        bool found = false;
        for (std::size_t i = 0; i < set.size(); ++i) {
            const bool range = i + 2 < set.size() && set[i + 1] == '-';
            found = found || (range ? path.front() >= set[i] && path.front() <= set[i + 2] : path.front() == set[i]);
            if (range) i += 2;
        }
        pattern.remove_prefix(end + 1);
        path.remove_prefix(1);
        return found == wanted;
    }
};

} // namespace

bool matches_glob(std::string_view pattern, std::string_view path) { return Matcher{}.matches(pattern, path); }

void WatchedFiles::add(const std::string& id, const json::Value& options) {
    for (const json::Value& watcher : options["watchers"].items()) {
        const json::Value& glob = watcher["globPattern"];
        if (glob.is_string()) {
            m_patterns.push_back({id, {}, glob.as_string()});
            continue;
        }
        const json::Value& base = glob["baseUri"];
        const std::string folder = path_of(base.is_string() ? base.as_string() : base["uri"].as_string());
        if (!folder.empty() && glob["pattern"].is_string()) m_patterns.push_back({id, folder, glob["pattern"].as_string()});
    }
}

void WatchedFiles::remove(const std::string& id) {
    std::erase_if(m_patterns, [&id](const Pattern& pattern) { return pattern.id == id; });
}

bool WatchedFiles::wants(const std::string& path) const {
    return std::any_of(m_patterns.begin(), m_patterns.end(), [&path](const Pattern& pattern) {
        if (pattern.folder.empty()) return matches_glob(pattern.glob, path) || matches_glob(pattern.glob, std::string_view(path).substr(1));
        if (!path.starts_with(pattern.folder)) return false;
        std::string_view rest = std::string_view(path).substr(pattern.folder.size());
        if (!pattern.folder.ends_with('/') && !rest.starts_with('/')) return false; // "/ab" is not in "/a"
        while (rest.starts_with('/')) rest.remove_prefix(1);
        return matches_glob(pattern.glob, rest);
    });
}

} // namespace guoi::lsp
