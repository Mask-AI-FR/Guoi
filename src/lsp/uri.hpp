// Language servers name files by address: file:///home/me/my%20project/a.py
#pragma once

#include <string>
#include <string_view>

namespace guoi::lsp {

[[nodiscard]] std::string uri_of(std::string_view path);
// Empty for anything that is not a file on this computer.
[[nodiscard]] std::string path_of(std::string_view uri);

} // namespace guoi::lsp
