#include "window/beginning.hpp"

#include "platform/files.hpp"

#include <filesystem>
#include <system_error>

namespace guoi::window {

Beginning find_beginning(const Start& start, const std::vector<std::string>& before) {
    Beginning out{start.folder, {}, start.files};
    const bool nothing_asked = start.folder.empty() && start.files.empty() && !start.empty;
    std::error_code error; // a folder that cannot be asked counts as gone
    if (nothing_asked && !before.empty() && std::filesystem::is_directory(before.front(), error)) out.folder = before.front();
    if (!out.folder.empty()) out.session = read_session(session_file(platform::state_folder(), out.folder));
    return out;
}

} // namespace guoi::window
