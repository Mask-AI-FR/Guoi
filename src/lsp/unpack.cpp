#include "lsp/unpack.hpp"

#include "platform/process.hpp"

#include <algorithm>
#include <sstream>
#include <vector>

namespace guoi::lsp {

namespace fs = std::filesystem;

namespace {

using Outcome = platform::Result<platform::Done>;

constexpr double kLongest = 300; // seconds, for a slow disk

Outcome run(std::vector<std::string> words) {
    const std::string program = words.front();
    platform::Command command;
    command.words = std::move(words);
    const platform::Finished finished = platform::run(command, kLongest);
    if (!finished.started) return Outcome::failed("The program " + program + " is needed to unpack it, and it is not on this computer.");
    if (finished.code != 0) return Outcome::failed("It could not be unpacked.");
    return platform::Done{};
}

// The names inside, before anything is written.
bool holds_only_safe_names(std::vector<std::string> words) {
    platform::Command command;
    command.words = std::move(words);
    const platform::Finished finished = platform::run(command, kLongest);
    return finished.started && finished.code == 0 && are_safe_names(finished.output);
}

Outcome unpack_tar(const fs::path& archive, int strip, const fs::path& into) {
    if (!holds_only_safe_names({"tar", "--list", "--file", archive.string()})) return Outcome::failed("The archive is not in order, so it was not opened.");
    return run({"tar", "--extract", "--no-same-owner", "--no-same-permissions", "--strip-components=" + std::to_string(strip), "--file", archive.string(),
                "--directory", into.string()});
}

// All of it or a failure: with half of a server in place nobody would know why it
// does not work.
Outcome move_all(const fs::path& from, const fs::path& into) {
    std::error_code error;
    for (fs::directory_iterator entry(from, error), end; !error && entry != end; entry.increment(error)) {
        fs::rename(entry->path(), into / entry->path().filename(), error);
        if (error) break; // the next step would forget it
    }
    return error ? Outcome::failed("It could not be unpacked: " + error.message() + ".") : Outcome(platform::Done{});
}

Outcome unpack_zip(const fs::path& archive, int strip, const fs::path& into) {
    if (!holds_only_safe_names({"unzip", "-Z1", archive.string()})) return Outcome::failed("The archive is not in order, so it was not opened.");
    const fs::path whole = into.string() + ".whole";
    if (const Outcome done = run({"unzip", "-q", archive.string(), "-d", whole.string()}); !done) return done;
    // unzip cannot leave out outer folders by itself.
    fs::path inner = whole;
    std::error_code error;
    for (int i = 0; i < strip; ++i) {
        const auto first = fs::directory_iterator(inner, error);
        // Behind a link there would be somebody's own files, and they would be moved.
        const bool is_folder = !error && first != fs::directory_iterator() && fs::is_directory(first->symlink_status(error));
        if (!is_folder) return Outcome::failed("The archive does not hold what was expected.");
        inner = first->path();
    }
    if (const Outcome done = move_all(inner, into); !done) return done;
    fs::remove_all(whole, error);
    return platform::Done{};
}

Outcome make_program(const fs::path& file, const fs::path& into) {
    std::error_code error;
    fs::rename(file, into, error);
    if (!error) fs::permissions(into, fs::perms::owner_all | fs::perms::group_read | fs::perms::group_exec | fs::perms::others_read | fs::perms::others_exec, error);
    return error ? Outcome::failed("It could not be put in place: " + error.message() + ".") : Outcome(platform::Done{});
}

} // namespace

bool are_safe_names(const std::string& listing) {
    std::istringstream lines(listing);
    for (std::string name; std::getline(lines, name);) {
        const fs::path path(name);
        if (path.is_absolute() || std::any_of(path.begin(), path.end(), [](const fs::path& part) { return part == ".."; })) return false;
    }
    return true;
}

bool stays_in_place(const fs::path& folder) {
    std::error_code error;
    const fs::path home = fs::canonical(folder, error);
    if (error) return false;
    // Links are looked at, not followed.
    for (fs::recursive_directory_iterator entry(home, error), end; !error && entry != end; entry.increment(error)) {
        const fs::file_status status = entry->symlink_status(error);
        if (fs::is_symlink(status)) {
            const fs::path target = fs::weakly_canonical(entry->path(), error);
            if (std::mismatch(home.begin(), home.end(), target.begin(), target.end()).first != home.end()) return false;
        } else if (!fs::is_regular_file(status) && !fs::is_directory(status)) {
            return false;
        }
    }
    return !error;
}

platform::Result<platform::Done> unpack(const fs::path& archive, const Download& download, const fs::path& into) {
    std::error_code error;
    const bool folder = download.pack == Download::Pack::tar || download.pack == Download::Pack::zip;
    fs::create_directories(folder ? into : into.parent_path(), error);
    if (error) return Outcome::failed("No folder could be made for it: " + error.message() + ".");
    switch (download.pack) {
    case Download::Pack::tar: return unpack_tar(archive, download.strip, into);
    case Download::Pack::zip: return unpack_zip(archive, download.strip, into);
    case Download::Pack::none: return make_program(archive, into);
    case Download::Pack::gzip: break;
    }
    // gzip wants to see its own ending, and leaves the file without it.
    const fs::path packed = archive.string() + ".gz";
    fs::rename(archive, packed, error);
    if (const Outcome done = run({"gzip", "--decompress", packed.string()}); !done) return done;
    return make_program(archive, into);
}

} // namespace guoi::lsp
