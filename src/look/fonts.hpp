// Signs that Inter and Obel Mono do not have come from the fonts of this
// computer: Chinese, Arabic, symbols, emoji.
#pragma once

#include <string>
#include <vector>

namespace guoi::look {

// Font files, best first: the desktop knows which ones fit the language of the
// user, and leaves out those that add no new sign. Starts programs and waits
// for them, so only from a helper thread. Nothing when nobody can say it.
[[nodiscard]] std::vector<std::string> fonts_of_this_computer();

} // namespace guoi::look
