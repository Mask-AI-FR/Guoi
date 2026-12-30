// The line of code at each of several places, for a list to choose from.
#pragma once

#include "lsp/servers.hpp"
#include "window/palette_rows.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace guoi::window {

// `open_text` gives the text of a file that is open, which may be newer than
// the one on disk. The others are read on a helper thread. A file that cannot
// be read gives an empty line: its name still helps.
void name_places(const std::vector<lsp::Place>& places, const std::function<std::optional<text::Text>(const std::string& path)>& open_text,
                 std::function<void(std::vector<NamedPlace>)> answer);

} // namespace guoi::window
