#include "window/release_info.hpp"

#include "json/json.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <filesystem>
#include <sstream>

namespace guoi::window {

namespace {

bool read_part(std::string_view& text, int& out) {
    if (text.empty() || !std::isdigit(static_cast<unsigned char>(text.front()))) return false;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), out);
    if (error != std::errc{} || out < 0) return false;
    text.remove_prefix(static_cast<std::size_t>(end - text.data()));
    return true;
}

std::optional<std::string> hex64(std::string_view text) {
    if (text.size() != 64) return std::nullopt;
    std::string out(64, '0');
    for (std::size_t i = 0; i < 64; ++i) {
        const unsigned char ch = static_cast<unsigned char>(text[i]);
        if (!std::isxdigit(ch)) return std::nullopt;
        out[i] = static_cast<char>(std::tolower(ch));
    }
    return out;
}

void take_asset(const json::Value& item, std::string_view ver, ReleaseInfo& out) {
    const std::string name = item["name"].as_string();
    const std::string url = item["browser_download_url"].as_string();
    const double raw_size = item["size"].as_number(-1);
    if (name.empty() || !url.starts_with(kReleaseDownloadPrefix) || raw_size < 0) return;
    const auto size = static_cast<std::uint64_t>(raw_size);
    const std::string v(ver);
    if (name == "SHA256SUMS" && size <= kMaxChecksums) out.sha256sums = ReleaseAsset{name, url, size};
    else if (size > kMaxPackageBytes) return;
    else if (name == "guoi-" + v + "-1-x86_64.pkg.tar.zst") out.arch = ReleaseAsset{name, url, size};
    else if (name == "guoi_" + v + "_amd64.deb") out.debian = ReleaseAsset{name, url, size};
    else if (name == "guoi-" + v + "-linux-x64.tar.gz") out.archive = ReleaseAsset{name, url, size};
}

} // namespace

std::optional<Version> parse_version(std::string_view text) {
    if (text.starts_with('v') || text.starts_with('V')) text.remove_prefix(1);
    Version out;
    if (!read_part(text, out.major) || !text.starts_with('.')) return std::nullopt;
    text.remove_prefix(1);
    if (!read_part(text, out.minor) || !text.starts_with('.')) return std::nullopt;
    text.remove_prefix(1);
    if (!read_part(text, out.patch) || !text.empty()) return std::nullopt;
    return out;
}

std::string written(Version version) {
    return std::to_string(version.major) + "." + std::to_string(version.minor) + "." + std::to_string(version.patch);
}

const ReleaseAsset* ReleaseInfo::asset_for(InstallKind kind) const {
    switch (kind) {
    case InstallKind::arch: return arch ? &*arch : nullptr;
    case InstallKind::debian: return debian ? &*debian : nullptr;
    case InstallKind::archive: return archive ? &*archive : nullptr;
    case InstallKind::manual: return nullptr;
    }
    return nullptr;
}

std::optional<ReleaseInfo> parse_release(std::string_view json_text) {
    const std::optional<json::Value> root = json::parse(json_text);
    if (!root || !root->is_object()) return std::nullopt;
    if ((*root)["draft"].as_bool(false) || (*root)["prerelease"].as_bool(false)) return std::nullopt;
    const std::optional<Version> version = parse_version((*root)["tag_name"].as_string());
    if (!version) return std::nullopt;
    ReleaseInfo out;
    out.version = *version;
    const std::string page = (*root)["html_url"].as_string();
    out.page_url = page.starts_with(kReleasePagePrefix) ? page : std::string(kReleasePagePrefix) + "tag/v" + written(*version);
    const std::string ver = written(*version);
    for (const json::Value& item : (*root)["assets"].items()) {
        if (item.is_object()) take_asset(item, ver, out);
    }
    return out;
}

std::optional<std::string> sha256_for(std::string_view sums_text, std::string_view file_name) {
    std::istringstream lines{std::string(sums_text)};
    for (std::string line; std::getline(lines, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() < 67 || line[64] != ' ' || (line[65] != ' ' && line[65] != '*')) continue;
        std::string_view name = std::string_view(line).substr(66);
        if (name.starts_with("./")) name.remove_prefix(2);
        if (name != file_name) continue;
        return hex64(std::string_view(line).substr(0, 64));
    }
    return std::nullopt;
}

bool are_safe_archive_names(std::string_view listing) {
    std::istringstream lines{std::string(listing)};
    for (std::string name; std::getline(lines, name);) {
        if (name.empty()) continue;
        const std::filesystem::path path(name);
        if (path.is_absolute() || std::ranges::any_of(path, [](const std::filesystem::path& part) { return part == ".."; })) return false;
    }
    return true;
}

} // namespace guoi::window
