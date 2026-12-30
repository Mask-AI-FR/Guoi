// Files outside the editor that a server wants to hear about, such as every
// *.go of the project when another program changes one.
#pragma once

#include "json/json.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace guoi::lsp {

// "**/*.{go,mod}": * and ? stay inside one folder, ** goes through all of them,
// {a,b} is a choice, [a-z] one letter.
[[nodiscard]] bool matches_glob(std::string_view pattern, std::string_view path);

class WatchedFiles {
public:
    // `options` as in client/registerCapability.
    void add(const std::string& id, const json::Value& options);
    void remove(const std::string& id);
    [[nodiscard]] bool empty() const { return m_patterns.empty(); }
    [[nodiscard]] bool wants(const std::string& path) const;

private:
    struct Pattern {
        std::string id;
        std::string folder; // empty: anywhere
        std::string glob;
    };
    std::vector<Pattern> m_patterns;
};

} // namespace guoi::lsp
