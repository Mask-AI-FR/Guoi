// Which files a search looks into: "*.py, shop/", "test", "!docs/".
#pragma once

#include "project/patterns.hpp"

#include <string_view>

namespace guoi::project {

class OnlyIn {
public:
    OnlyIn() = default;
    // Several with commas between them. A word alone is any file or folder with
    // it in its name; with "!" in front, those are left out. The rest is
    // written as in .gitignore.
    explicit OnlyIn(std::string_view typed);

    [[nodiscard]] bool takes(std::string_view path_from_root) const;

private:
    Patterns m_wanted;
    Patterns m_unwanted;
};

} // namespace guoi::project
