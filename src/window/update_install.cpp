#include "window/update_install.hpp"

#include "platform/files.hpp"
#include "platform/process.hpp"
#include "platform/unfinished.hpp"

#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <system_error>
#include <vector>

namespace guoi::window {

namespace fs = std::filesystem;

namespace {

using Step = std::function<void(const std::string&)>;
constexpr std::chrono::milliseconds kPoll(120);
constexpr std::uint64_t kMegabyte = 1000 * 1000;

std::string trimmed(std::string_view words) {
    const std::size_t first = words.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return {};
    return std::string(words.substr(first, words.find_last_not_of(" \t\r\n") - first + 1));
}

std::string last_line(std::string_view text) {
    const std::string clean = trimmed(text);
    const std::size_t nl = clean.rfind('\n');
    const std::string_view line = nl == std::string_view::npos ? std::string_view(clean) : std::string_view(clean).substr(nl + 1);
    return std::string(line.substr(0, 200));
}

std::string single_quoted(std::string_view words) {
    std::string out = "'";
    for (const char ch : words) {
        if (ch == '\'') out += "'\\''";
        else out += ch;
    }
    return out + "'";
}

std::string shown_mb(std::uint64_t bytes) {
    return std::to_string(std::max<std::uint64_t>(1, (bytes + kMegabyte / 2) / kMegabyte)) + " MB";
}

std::string curl_reason(int code) {
    switch (code) {
    case 5: case 6: case 7: return "Could not reach GitHub. Check your internet connection and try again.";
    case 18: case 28: case 52: case 56: return "The download was interrupted. Try again.";
    case 22: return "The release file could not be found on GitHub.";
    case 23: return "Could not write the downloaded file to disk.";
    case 35: case 51: case 58: case 60: case 77: return "Could not verify the secure connection to GitHub.";
    case 63: return "The downloaded file was larger than expected, so it was rejected.";
    default: return "Download failed (curl " + std::to_string(code) + ").";
    }
}

struct Run {
    bool started = false;
    int code = -1;
    std::string complaints;
};

Run run_cancelable(const platform::Command& command, const platform::Cancel& cancel, const std::function<void()>& tick) {
    struct {
        std::mutex mutex;
        std::condition_variable done;
        bool ended = false;
        Run run;
    } shared;
    platform::Process::Listener listener;
    listener.errors = [&shared](std::string_view bytes) {
        const std::lock_guard lock(shared.mutex);
        shared.run.complaints += bytes;
        if (shared.run.complaints.size() > 4000) shared.run.complaints.erase(0, shared.run.complaints.size() - 4000);
    };
    listener.ended = [&shared](int code) {
        const std::lock_guard lock(shared.mutex);
        shared.run.code = code;
        shared.ended = true;
        shared.done.notify_all();
    };
    std::unique_ptr<platform::Process> process = platform::Process::start(command, std::move(listener));
    if (!process) return {};
    shared.run.started = true;
    while (!cancel.cancelled()) {
        {
            std::unique_lock lock(shared.mutex);
            if (shared.done.wait_for(lock, kPoll, [&shared] { return shared.ended; })) break;
        }
        tick();
    }
    process.reset();
    return shared.run;
}

fs::path make_private_staging(const Version& version) {
    static std::atomic<int> serial = 0;
    const fs::path base = platform::cache_folder() / "update";
    const fs::path dir = base / ("v" + written(version) + "-" + std::to_string(::getpid()) + "-" + std::to_string(++serial));
    std::error_code error;
    fs::create_directories(dir, error);
    // Private to this user so no other local account can swap the package before install.
    fs::permissions(base, fs::perms::owner_all, fs::perm_options::replace, error);
    fs::permissions(dir, fs::perms::owner_all, fs::perm_options::replace, error);
    return error ? fs::path{} : dir;
}

struct DownloadSpec {
    std::string url;
    fs::path dest;
    std::uint64_t limit = 0;
    std::uint64_t expected_size = 0;
};

platform::Result<platform::Done> download_file(const DownloadSpec& spec, const platform::Cancel& cancel, const Step& step) {
    if (platform::find_program("curl").empty()) return platform::Result<platform::Done>::failed("The program curl is needed to download updates.");
    platform::Command command;
    command.words = {"curl", "-q", "--fail", "--location", "--max-redirs", "5", "--proto", "=https", "--proto-redir", "=https", "--tlsv1.2",
                     "--connect-timeout", "20", "--speed-limit", "1000", "--speed-time", "30", "--max-filesize", std::to_string(spec.limit),
                     "--silent", "--show-error", "--output", spec.dest.string(), spec.url};
    const auto tick = [&] {
        if (spec.expected_size < 2 * kMegabyte) return;
        std::error_code error;
        const std::uintmax_t got = fs::file_size(spec.dest, error);
        if (!error) step("Downloading " + std::to_string(std::min<std::uint64_t>(got, spec.expected_size) / kMegabyte) + " of " + shown_mb(spec.expected_size));
    };
    const Run run = run_cancelable(command, cancel, tick);
    if (cancel.cancelled()) return platform::Result<platform::Done>::failed("Stopped.");
    if (!run.started) return platform::Result<platform::Done>::failed("Could not start curl.");
    return run.code == 0 ? platform::Result<platform::Done>(platform::Done{}) : platform::Result<platform::Done>::failed(curl_reason(run.code));
}

bool verify_sha256(const fs::path& file, std::string_view expected) {
    const platform::Finished done = platform::run({{"sha256sum", "--binary", file.string()}}, 120);
    if (!done.started || done.code != 0 || done.output.size() < 64) return false;
    std::string got = done.output.substr(0, 64);
    for (char& ch : got) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return got == expected;
}

bool stays_in_place(const fs::path& folder) {
    std::error_code error;
    const fs::path root = fs::canonical(folder, error);
    if (error) return false;
    for (fs::recursive_directory_iterator entry(root, error), end; !error && entry != end; entry.increment(error)) {
        const fs::file_status st = entry->symlink_status(error);
        if (fs::is_symlink(st)) {
            const fs::path target = fs::weakly_canonical(entry->path(), error);
            if (std::mismatch(root.begin(), root.end(), target.begin(), target.end()).first != root.end()) return false;
        } else if (!fs::is_regular_file(st) && !fs::is_directory(st)) {
            return false;
        }
    }
    return !error;
}

InstallOutcome install_archive_package(const fs::path& pkg, const fs::path& prefix, const Step& step) {
    step("Unpacking");
    const platform::Finished listed = platform::run({{"tar", "--list", "--file", pkg.string()}}, 120);
    if (!listed.started) return {InstallOutcome::Status::failed, "The program tar is needed to unpack the update."};
    if (listed.code != 0 || !are_safe_archive_names(listed.output)) {
        return {InstallOutcome::Status::failed, "The downloaded archive has unsafe paths, so it was not unpacked."};
    }
    // Extract on the same filesystem as `prefix` so rename() swaps atomically.
    const fs::path unpacked = prefix / (".guoi-update-" + std::to_string(::getpid()));
    std::error_code error;
    fs::remove_all(unpacked, error);
    fs::create_directories(unpacked, error);
    if (error) return {InstallOutcome::Status::failed, "Could not prepare update folder: " + error.message()};
    const platform::Finished extracted = platform::run(
        {{"tar", "--extract", "--no-same-owner", "--strip-components=1", "--file", pkg.string(), "--directory", unpacked.string()}}, 300);
    if (!extracted.started || extracted.code != 0) {
        fs::remove_all(unpacked, error);
        return {InstallOutcome::Status::failed, "Could not unpack the downloaded archive."};
    }
    step("Installing");
    const platform::Result<platform::Done> swapped = install_archive_tree(unpacked, prefix);
    fs::remove_all(unpacked, error);
    if (!swapped) return {InstallOutcome::Status::failed, swapped.reason()};
    return {InstallOutcome::Status::done, {}};
}

InstallOutcome install_system_package(const fs::path& pkg, const fs::path& staging, InstallKind kind, const Step& step) {
    step("Installing");
    const std::string fallback = (kind == InstallKind::arch ? "sudo pacman -U -- " : "sudo apt install -- ") + single_quoted(pkg.string());
    if (platform::find_program("pkexec").empty()) return {InstallOutcome::Status::needs_terminal, fallback, staging};
    platform::Command cmd;
    if (kind == InstallKind::arch) cmd.words = {"pkexec", "pacman", "-U", "--noconfirm", pkg.string()};
    else cmd.words = {"pkexec", "apt-get", "install", "-y", pkg.string()};
    const platform::Finished done = platform::run(cmd, 300);
    if (done.started && done.code == 0) return {InstallOutcome::Status::done, {}};
    if (done.started && done.code == 126) return {InstallOutcome::Status::cancelled, {}};
    const bool no_agent = !done.started || done.code == 127 || done.errors.find("authentication agent") != std::string::npos;
    if (no_agent) return {InstallOutcome::Status::needs_terminal, fallback, staging};
    const std::string why = last_line(done.errors.empty() ? done.output : done.errors);
    return {InstallOutcome::Status::failed, "Could not install the update." + (why.empty() ? "" : " " + why)};
}

} // namespace

fs::path own_executable() {
    std::error_code error;
    fs::path path = fs::read_symlink("/proc/self/exe", error);
    if (error) return {};
    std::string text = path.string();
    constexpr std::string_view kDeleted = " (deleted)";
    if (text.ends_with(kDeleted)) text.erase(text.size() - kDeleted.size());
    return fs::path(text);
}

InstallKind detect_install(const fs::path& exe_path) {
    if (exe_path.empty()) return InstallKind::manual;
    if (!platform::find_program("pacman").empty()) {
        const platform::Finished done = platform::run({{"pacman", "-Qoq", exe_path.string()}}, 10);
        if (done.started && done.code == 0 && trimmed(done.output) == "guoi") return InstallKind::arch;
    }
    if (!platform::find_program("dpkg").empty()) {
        const platform::Finished done = platform::run({{"dpkg", "-S", exe_path.string()}}, 10);
        if (done.started && done.code == 0 && done.output.starts_with("guoi:")) return InstallKind::debian;
    }
    std::error_code error;
    const fs::path bin = exe_path.parent_path();
    const fs::path prefix = bin.parent_path();
    const bool looks_like_install = bin.filename() == "bin" && fs::is_directory(prefix / "lib/guoi", error) && fs::is_directory(prefix / "share/guoi", error);
    if (looks_like_install && ::access(prefix.c_str(), W_OK) == 0 && ::access(bin.c_str(), W_OK) == 0) return InstallKind::archive;
    return InstallKind::manual;
}

ReleaseCheck fetch_latest_release(std::string_view current_version) {
    if (platform::find_program("curl").empty()) return {std::nullopt, "The program curl is needed to check for updates."};
    platform::Command cmd;
    cmd.words = {"curl", "-q", "--fail", "--location", "--max-redirs", "5", "--proto", "=https", "--proto-redir", "=https", "--tlsv1.2",
                 "--connect-timeout", "15", "--max-time", "30", "--max-filesize", std::to_string(kMaxReleaseJson), "--silent", "--show-error",
                 "-H", "Accept: application/vnd.github+json", "-H", "User-Agent: Guoi/" + std::string(current_version),
                 std::string(kLatestReleaseUrl)};
    const platform::Finished done = platform::run(cmd, 35, static_cast<std::size_t>(kMaxReleaseJson));
    if (!done.started) return {std::nullopt, "Could not start curl."};
    if (done.code != 0) return {std::nullopt, curl_reason(done.code)};
    std::optional<ReleaseInfo> parsed = parse_release(done.output);
    if (!parsed) return {std::nullopt, "GitHub returned an unreadable release description."};
    return {std::move(parsed), {}};
}

platform::Result<platform::Done> install_archive_tree(const fs::path& unpacked, const fs::path& prefix) {
    using Outcome = platform::Result<platform::Done>;
    std::error_code error;
    if (!stays_in_place(unpacked)) return Outcome::failed("The archive contains unsafe links, so it was not installed.");
    if (!fs::is_regular_file(unpacked / "bin/guoi", error) || !fs::is_directory(unpacked / "lib/guoi", error) ||
        !fs::is_directory(unpacked / "share/guoi", error)) {
        return Outcome::failed("The archive does not contain a complete Guoi installation.");
    }
    fs::permissions(unpacked / "bin/guoi", fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec | fs::perms::others_read | fs::perms::others_exec, error);

    const auto finish = platform::must_finish();
    const fs::path backup = prefix / (".guoi-old-" + std::to_string(::getpid()));
    fs::remove_all(backup, error);
    fs::create_directories(backup, error);
    if (error) return Outcome::failed("Could not create backup folder: " + error.message());

    // Only Guoi's own paths are touched so shared prefixes like ~/.local stay intact.
    struct Entry { const char* rel; bool required; };
    constexpr Entry kEntries[] = {{"bin/guoi", true}, {"lib/guoi", true}, {"share/guoi", true},
                                  {"share/applications/guoi.desktop", false}, {"share/icons/hicolor/scalable/apps/guoi.svg", false}};
    std::vector<fs::path> swapped;
    const auto rollback = [&] {
        std::error_code ignore;
        for (auto it = swapped.rbegin(); it != swapped.rend(); ++it) {
            fs::remove_all(prefix / *it, ignore);
            if (fs::exists(backup / *it, ignore)) fs::rename(backup / *it, prefix / *it, ignore);
        }
        fs::remove_all(backup, ignore);
    };
    for (const Entry& entry : kEntries) {
        const fs::path src = unpacked / entry.rel;
        if (!fs::exists(src, error)) {
            if (!entry.required) continue;
            rollback();
            return Outcome::failed("Missing " + std::string(entry.rel) + " in update archive.");
        }
        const fs::path dst = prefix / entry.rel;
        const fs::path old = backup / entry.rel;
        fs::create_directories(dst.parent_path(), error);
        fs::create_directories(old.parent_path(), error);
        if (fs::exists(dst, error)) {
            fs::rename(dst, old, error);
            if (error) { rollback(); return Outcome::failed("Could not replace " + std::string(entry.rel) + ": " + error.message()); }
        }
        fs::rename(src, dst, error);
        if (error) {
            std::error_code ignore;
            if (fs::exists(old, ignore)) fs::rename(old, dst, ignore);
            rollback();
            return Outcome::failed("Could not install " + std::string(entry.rel) + ": " + error.message());
        }
        swapped.emplace_back(entry.rel);
    }
    fs::remove_all(backup, error);
    return platform::Done{};
}

InstallOutcome download_and_install(const InstallRequest& request, const platform::Cancel& cancel, const Step& step) {
    const ReleaseAsset* asset = request.release.asset_for(request.kind);
    if (!asset || !request.release.sha256sums) {
        return {InstallOutcome::Status::failed, "This release does not include a verified download for your system."};
    }
    const fs::path staging = make_private_staging(request.release.version);
    if (staging.empty()) return {InstallOutcome::Status::failed, "Could not create a temporary folder for the update."};
    auto cleanup = [&staging] {
        std::error_code ignore;
        fs::remove_all(staging, ignore);
    };
    const fs::path sums_file = staging / "SHA256SUMS";
    step("Downloading checksums");
    if (const auto done = download_file({request.release.sha256sums->url, sums_file, kMaxChecksums, request.release.sha256sums->size}, cancel, step); !done) {
        cleanup();
        return {cancel.cancelled() ? InstallOutcome::Status::cancelled : InstallOutcome::Status::failed, done.reason()};
    }
    const platform::Result<std::string> sums_text = platform::read_file(sums_file, kMaxChecksums);
    const std::optional<std::string> expected = sums_text ? sha256_for(*sums_text, asset->name) : std::nullopt;
    if (!expected) {
        cleanup();
        return {InstallOutcome::Status::failed, "SHA256SUMS did not list this file, so nothing was installed."};
    }
    const fs::path pkg = staging / asset->name;
    step("Downloading");
    if (const auto done = download_file({asset->url, pkg, kMaxPackageBytes, asset->size}, cancel, step); !done) {
        cleanup();
        return {cancel.cancelled() ? InstallOutcome::Status::cancelled : InstallOutcome::Status::failed, done.reason()};
    }
    step("Checking download");
    if (!verify_sha256(pkg, *expected)) {
        cleanup();
        return {InstallOutcome::Status::failed, "What arrived did not match SHA256SUMS, so it was thrown away."};
    }
    if (cancel.cancelled()) {
        cleanup();
        return {InstallOutcome::Status::cancelled, {}};
    }
    if (request.kind == InstallKind::archive) {
        const InstallOutcome outcome = install_archive_package(pkg, request.exe_path.parent_path().parent_path(), step);
        cleanup();
        return outcome;
    }
    const InstallOutcome outcome = install_system_package(pkg, staging, request.kind, step);
    if (outcome.status != InstallOutcome::Status::needs_terminal) cleanup();
    return outcome;
}

} // namespace guoi::window
