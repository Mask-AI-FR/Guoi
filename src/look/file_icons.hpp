// Which coloured drawing belongs to a file name. Views use look::file_icon().
#pragma once

#include "look/tokens.hpp"

#include <memory>
#include <string>
#include <string_view>

namespace guoi::look {

// Name of a drawing of the Material Icon Theme: "python", "docker". The exact
// file name counts first, then the longest known ending ("test.ts" before
// "ts"), then the language of the file. "file" when nothing fits.
[[nodiscard]] std::string file_icon_name(std::string_view file_name, Shade shade);

// The drawing as SVG text, read from disk once. Null when it is not there.
[[nodiscard]] std::shared_ptr<const std::string> file_icon_svg(const std::string& icon_name);

// Reads the list of names on a helper thread, so the first tree need not wait.
void prepare_file_icons();

} // namespace guoi::look
