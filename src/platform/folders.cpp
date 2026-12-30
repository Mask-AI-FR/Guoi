// Where the app keeps its own things, and where the user's are.
#include "platform/files.hpp"

#include <cstdlib>
#include <system_error>

namespace guoi::platform {

namespace {

fs::path from_environment(const char* name, const fs::path& fallback) {
    const char* value = std::getenv(name);
    return value && *value == '/' ? fs::path(value) : fallback;
}

} // namespace

fs::path home_folder() { return from_environment("HOME", "/"); }
fs::path config_folder() { return from_environment("XDG_CONFIG_HOME", home_folder() / ".config") / "guoi"; }
fs::path data_folder() { return from_environment("XDG_DATA_HOME", home_folder() / ".local/share") / "guoi"; }
fs::path state_folder() { return from_environment("XDG_STATE_HOME", home_folder() / ".local/state") / "guoi"; }
fs::path cache_folder() { return from_environment("XDG_CACHE_HOME", home_folder() / ".cache") / "guoi"; }

fs::path resource_folder() {
    if (const char* chosen = std::getenv("GUOI_RESOURCES"); chosen && *chosen) return chosen;
    std::error_code error;
    const fs::path program = fs::read_symlink("/proc/self/exe", error);
    for (const char* place : {"resources", "../share/guoi"}) {
        fs::path candidate = (program.parent_path() / place).lexically_normal();
        if (fs::is_directory(candidate, error)) return candidate;
    }
    return program.parent_path() / "resources";
}

std::string shown(const fs::path& path) {
    const std::string full = path.string();
    const std::string home = home_folder().string();
    if (home.size() > 1 && full.starts_with(home) && (full.size() == home.size() || full[home.size()] == '/')) {
        return "~" + full.substr(home.size());
    }
    return full;
}

} // namespace guoi::platform
