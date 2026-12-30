#include "settings/trust.hpp"

#include "json/json.hpp"
#include "platform/files.hpp"

#include <algorithm>
#include <atomic>
#include <mutex>

namespace guoi::settings {

namespace fs = std::filesystem;

namespace {

std::mutex g_file; // two answers at the same moment must not lose one
std::atomic<int> g_yes_count = 0;

fs::path list_file() { return platform::data_folder() / "trusted_folders.json"; }

// The folder itself, not a link that may point elsewhere tomorrow.
fs::path real(const fs::path& folder) {
    std::error_code error; // then it is taken as it is written
    fs::path out = fs::weakly_canonical(folder, error);
    return error ? folder : out;
}

// Fails closed: a list that cannot be read trusts nobody, and the question
// is simply asked again.
json::Value trusted_folders() {
    const auto bytes = platform::read_file(list_file(), 1u << 20);
    const std::optional<json::Value> all = bytes ? json::parse(*bytes) : std::nullopt;
    return all && (*all)["folders"].is_array() ? (*all)["folders"] : json::Value(json::Array{});
}

bool is_inside(const fs::path& path, const fs::path& folder) {
    return folder.is_absolute() && std::mismatch(folder.begin(), folder.end(), path.begin(), path.end()).first == folder.end();
}

} // namespace

bool is_trusted(const fs::path& folder) {
    const std::lock_guard lock(g_file);
    const json::Value folders = trusted_folders();
    return std::any_of(folders.items().begin(), folders.items().end(), [place = real(folder)](const json::Value& known) { return is_inside(place, known.as_string()); });
}

platform::Result<platform::Done> trust(const fs::path& folder) {
    if (is_trusted(folder)) return platform::Done{};
    const std::lock_guard lock(g_file);
    json::Value folders = trusted_folders();
    folders.push(real(folder).string());
    auto written = platform::write_private_file(list_file(), json::dump(json::Value::object({{"folders", std::move(folders)}})));
    if (written) ++g_yes_count;
    return written;
}

bool holds_home(const fs::path& folder) { return is_inside(real(platform::home_folder()), real(folder)); }

int yes_count() { return g_yes_count; }

} // namespace guoi::settings
