#include "terminal/tab_names.hpp"

#include "platform/files.hpp"
#include "terminal/session.hpp"

#include <filesystem>
#include <map>

namespace guoi::terminal {

std::string name_of(const Session& session) { return session.busy() ? session.program_name() : name_of_folder(session.folder()); }

std::string name_of_folder(const std::string& folder) {
    const std::filesystem::path path(folder);
    if (path == platform::home_folder()) return "Home";
    return path.has_filename() ? path.filename().string() : folder; // the top of the disk has no name
}

std::vector<std::string> told_apart(std::vector<std::string> names) {
    std::map<std::string, int> seen;
    for (std::string& name : names) {
        const int number = ++seen[name];
        if (number > 1) name += " " + std::to_string(number);
    }
    return names;
}

} // namespace guoi::terminal
