// Patterns the way .gitignore writes them: "*.log", "/build/", "!keep.log",
// "docs/**/*.pdf". Works like Git, byte by byte.
#pragma once

#include <bitset>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::project {

class Patterns {
public:
    Patterns() = default;
    // One pattern per line, with comments and empty lines as in .gitignore.
    explicit Patterns(std::string_view lines);

    enum class Verdict { nothing, hide, keep };
    // `path` starts at the folder the patterns belong to: "web/App.tsx". The
    // last pattern that fits decides. Says nothing about what a folder above
    // means for this path: whoever walks through the folders knows that.
    [[nodiscard]] Verdict decide(std::string_view path, bool folder) const;
    [[nodiscard]] bool empty() const { return m_all.empty(); }

    // One place in a name: a character, "?", "*" or "[a-z]".
    struct Piece {
        enum class Kind { character, any, many, set };
        Kind kind = Kind::character;
        char character = 0;
        std::bitset<256> set;
    };
    // What stands between two slashes. "**" fits any number of folders.
    struct Segment {
        std::vector<Piece> pieces;
        bool any_depth = false;
    };

private:
    struct One {
        bool keep = false;         // "!": shows again what a line before it hid
        bool folders_only = false; // "build/"
        bool name_only = false;    // no slash inside: fits in every folder
        bool only_ending = false;  // "*.log": `start` is what the name ends with
        std::string start;         // the part without special characters
        std::vector<Segment> rest; // from there on
    };
    [[nodiscard]] static bool fits(const One& one, std::string_view text);
    void add(std::string_view line);
    std::vector<One> m_all;
};

} // namespace guoi::project
