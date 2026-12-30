// The bar above a difference: which file, where it is, and what can be done.
#pragma once

#include "git/repository.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <string>

namespace guoi::git {

struct DiffBar {
    std::string path;
    const Repository* repository = nullptr; // nothing for two given texts; they have names instead
    const FileChange* change = nullptr;     // nothing when the file has no changes any more
    std::string before_name;
    std::string now_name;
    std::function<void(int direction)> step; // to the next (+1) or previous (-1) change; empty when all are in sight
    bool side_by_side = false;
    std::function<void(bool)> show_side_by_side; // empty when there is no room for it
    std::function<void()> undo;
};
[[nodiscard]] bamboo::Element diff_bar(bamboo::Ui& ui, const DiffBar& bar);

// Says which side is which, right above the two columns.
[[nodiscard]] bamboo::Element column_names(const DiffBar& bar);
inline constexpr float kColumnNames = 25; // its height

} // namespace guoi::git
