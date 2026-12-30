// The line drawings themselves. Views use look::icon(), not this.
#pragma once

#include <string_view>
#include <vector>

namespace guoi::look {

// The shapes of one icon as SVG, without the <svg> around them. Empty when
// there is no icon of that name.
[[nodiscard]] std::string_view line_icon_shapes(std::string_view name);
[[nodiscard]] std::vector<std::string_view> line_icon_names();

} // namespace guoi::look
