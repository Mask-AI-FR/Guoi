// The best files for a few typed letters.
#pragma once

#include "project/catalog.hpp"
#include "project/index.hpp"

#include <functional>
#include <string>
#include <vector>

namespace guoi::project {

struct Question {
    std::string typed;
    int most = 0;
    std::vector<std::string> recent; // from the root; the file opened last is the first
};

// Best first. `path` of the finds stays empty. `given_up` is asked all the time
// and ends the work early. Takes a while in a big project: helper threads only.
[[nodiscard]] std::vector<Index::Found> best_files(const Catalog::Folders& folders, const Question& question,
                                                   const std::function<bool()>& given_up);

} // namespace guoi::project
