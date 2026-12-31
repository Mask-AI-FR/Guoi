// Reading GitHub's latest release description and SHA256SUMS. No network or disk here.
#pragma once

#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace guoi::window {

struct Version {
    int major = 0;
    int minor = 0;
    int patch = 0;
    auto operator<=>(const Version&) const = default;
};

// "0.2.0" or "v0.2.0". Prereleases such as "0.3.0-rc1" return nothing.
[[nodiscard]] std::optional<Version> parse_version(std::string_view text);
[[nodiscard]] std::string written(Version version);

enum class InstallKind { archive, arch, debian, manual };

struct ReleaseAsset {
    std::string name;
    std::string url;
    std::uint64_t size = 0;
};

struct ReleaseInfo {
    Version version;
    std::string page_url;
    std::optional<ReleaseAsset> sha256sums;
    std::optional<ReleaseAsset> arch;
    std::optional<ReleaseAsset> debian;
    std::optional<ReleaseAsset> archive;

    [[nodiscard]] const ReleaseAsset* asset_for(InstallKind kind) const;
};

inline constexpr std::string_view kLatestReleaseUrl = "https://api.github.com/repos/Mask-AI-FR/Guoi/releases/latest";
inline constexpr std::string_view kReleasePagePrefix = "https://github.com/Mask-AI-FR/Guoi/releases/";
inline constexpr std::string_view kReleaseDownloadPrefix = "https://github.com/Mask-AI-FR/Guoi/releases/download/";
inline constexpr std::uint64_t kMaxReleaseJson = 256ull * 1024;
inline constexpr std::uint64_t kMaxChecksums = 16ull * 1024;
inline constexpr std::uint64_t kMaxPackageBytes = 150ull * 1024 * 1024;

// Parses the JSON from GitHub's latest-release endpoint. Drafts, prereleases
// and assets outside Guoi's own release URLs are ignored.
[[nodiscard]] std::optional<ReleaseInfo> parse_release(std::string_view json_text);

// Finds the 64-character lowercase SHA-256 hex digest for `file_name` in SHA256SUMS.
[[nodiscard]] std::optional<std::string> sha256_for(std::string_view sums_text, std::string_view file_name);

// True when every entry of `tar --list` stays relative with no `..` component.
[[nodiscard]] bool are_safe_archive_names(std::string_view listing);

} // namespace guoi::window
