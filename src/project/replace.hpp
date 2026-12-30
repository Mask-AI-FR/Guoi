// Replacing what a search found, in one file. The file is read again first: only
// matches that still stand where the list showed them, in the same line, are
// touched. All other bytes stay.
#pragma once

#include "platform/result.hpp"
#include "project/hits.hpp"
#include "text/matcher.hpp"
#include "text/text.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace guoi::project {

struct ReplaceOrder {
    struct Place {
        text::Range range;
        std::string becomes; // as it was shown before somebody said yes
        std::size_t line = 0; // number_of() the line it was shown in
    };
    std::string path;
    std::vector<Place> places;        // in the order of the file
    std::vector<text::Range> others;  // the matches that stay in the list
    std::optional<text::Text> open;   // when it is open and changed: what to look at
};

// What will happen, worked out without changing anything.
struct ReplacePlan {
    std::string path;
    std::string trouble; // why nothing can be done, in words for the screen; else empty
    // For a file that is open.
    std::vector<std::pair<text::Range, std::string>> edits;
    // For one that is not: all of its new bytes, and what it was when it was read.
    std::string bytes;
    std::uint64_t stamp = 0;
    std::vector<Hit> left; // the other matches of the list, where they are then
    Left own;              // the same, to know the file again later
};

// What one match becomes.
[[nodiscard]] std::string replaced(const Hit& hit, const text::SearchFor& wanted, const std::string& replacement);

// Helper threads only.
[[nodiscard]] ReplacePlan plan_replace(const ReplaceOrder& order, const text::SearchFor& wanted, const std::string& replacement);
[[nodiscard]] platform::Result<platform::Done> write_plan(const ReplacePlan& plan);

} // namespace guoi::project
