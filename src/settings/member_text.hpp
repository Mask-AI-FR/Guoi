// Changes single values in the text of a JSON file and leaves everything else
// as somebody wrote it: comments, order, blank lines, values Guoi does not know.
#pragma once

#include "json/json.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace guoi::settings {

// Where a value is: {"shortcuts", "file.save"} is the member "file.save" of
// the member "shortcuts". `text` must be an object that json::parse() can read.
using Way = std::vector<std::string>;

// Writes the value there; adds the member, at the end, when it is missing.
[[nodiscard]] std::string with_value(std::string text, const Way& way, const json::Value& value);
[[nodiscard]] std::string without_value(std::string text, const Way& way);

} // namespace guoi::settings
