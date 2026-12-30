// The underlined places of a file, such as errors. They move along with the
// text until whoever set them sends new ones.
#pragma once

#include "editor/view.hpp"

#include <vector>

namespace guoi::editor {

class Marks {
public:
    void set(std::vector<Mark> marks);
    [[nodiscard]] const std::vector<Mark>& all() const { return m_marks; } // by where they start
    void follow(const std::vector<text::Change>& changes);

private:
    std::vector<Mark> m_marks;
};

} // namespace guoi::editor
