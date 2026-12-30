// What is in one folder, read from disk.
#pragma once

#include "project/index.hpp"
#include "project/rules.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::project {

struct Listing {
    std::vector<Entry> entries; // folders first, then by name; never ".git"
    RulesPtr rules;             // for what is inside
    Rules::Marks marks;
    std::string trouble;        // why it could not be read, for the person at the screen
};

// `above` are the rules of the folder this one is in. Blocks: helper threads only.
[[nodiscard]] Listing read_folder(const std::string& path, const RulesPtr& above);

// The folder a file or folder is in.
[[nodiscard]] std::string parent_of(const std::string& path);
[[nodiscard]] std::string name_of(const std::string& path);
[[nodiscard]] std::string path_in(const std::string& folder, const std::string& name);
// "shop/orders.py" for a file of the project in `root`.
[[nodiscard]] std::string from_root(const std::string& path, const std::string& root);
// The same for a path a person copied somewhere else: "/work/shop/src/app.py",
// "~/shop/src/app.py" or "./src/app.py". Nothing when it is none of these.
[[nodiscard]] std::optional<std::string> pasted_path(std::string_view typed, const std::string& root);
// Where a link leads, with all links on the way followed. Empty when nowhere.
[[nodiscard]] std::string real_path(const std::string& path);
// True for `folder` itself and everything below it.
[[nodiscard]] bool is_inside(std::string_view path, std::string_view folder);

} // namespace guoi::project
