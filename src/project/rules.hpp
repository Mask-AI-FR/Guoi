// Which files and folders of a project are hidden: every .gitignore from the
// top of its repository down, then what the repository itself and the user hide.
#pragma once

#include "project/patterns.hpp"

#include <memory>
#include <string>

namespace guoi::project {

class Rules;
using RulesPtr = std::shared_ptr<const Rules>;

// The rules for what is directly inside one folder. Never changes, so all
// folders without a .gitignore of their own share the one from above.
class Rules : public std::enable_shared_from_this<Rules> {
public:
    // What the folders above say about `folder`, which gets opened. `everywhere`
    // holds the patterns of the user for all projects. Reads files.
    [[nodiscard]] static RulesPtr above(const std::string& folder, Patterns everywhere);
    // The same for a folder somewhere below it; `top` is what above() gave.
    [[nodiscard]] static RulesPtr above(const RulesPtr& top, const std::string& root, const std::string& folder);

    // What a folder holds that changes the rules in it.
    struct Marks {
        bool gitignore = false;
        bool repository = false; // a .git
    };
    [[nodiscard]] static Marks marks_in(const std::string& folder);
    // One step down, into a folder that is not hidden itself.
    [[nodiscard]] RulesPtr inside(const std::string& folder, Marks marks) const;
    // The rules in a hidden folder: all is hidden.
    [[nodiscard]] RulesPtr hidden() const;

    [[nodiscard]] bool hides(const std::string& path, bool folder) const;

private:
    struct Level {
        std::size_t skip = 0; // the part of a path that names the folder of these patterns
        Patterns patterns;
        std::shared_ptr<const Level> next; // asked when these patterns say nothing
    };
    static std::shared_ptr<const Level> level(const std::string& folder, Patterns patterns, std::shared_ptr<const Level> next);
    [[nodiscard]] static std::shared_ptr<Rules> fresh(const std::string& folder, std::shared_ptr<const Patterns> everywhere);

    std::shared_ptr<const Patterns> m_everywhere;
    std::shared_ptr<const Level> m_first;
    bool m_any_gitignore = false;
    bool m_all = false;
};

// The user's own list for all projects, as Git finds it. Reads files and asks Git.
[[nodiscard]] Patterns patterns_everywhere();

} // namespace guoi::project
