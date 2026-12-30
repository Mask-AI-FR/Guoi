#include "lsp/installer.hpp"

#include "lsp/unpack.hpp"
#include "platform/process.hpp"

#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <system_error>
#include <vector>

namespace guoi::lsp {

namespace fs = std::filesystem;

namespace {

using Outcome = platform::Result<platform::Done>;
using Step = std::function<void(const std::string&)>;

constexpr std::chrono::milliseconds kLookAgain(100);
constexpr std::uint64_t kMegabyte = 1000 * 1000;
constexpr const char* kWrongFile = "What arrived is not the file Guoi expects, so it was thrown away.";

// Two windows may install the same server at the same moment.
std::string unique_ending() {
    static std::atomic<int> count = 0;
    return "-" + std::to_string(::getpid()) + "-" + std::to_string(++count);
}

// The folder everything is made in. Whatever happens, it is gone at the end.
struct Workshop {
    fs::path folder;
    explicit Workshop(const fs::path& home) : folder(home.parent_path() / (".new-" + home.filename().string() + unique_ending())) {
        std::error_code error; // the first use of the folder reports it
        fs::remove_all(folder, error);
        fs::create_directories(folder / "tree", error);
    }
    ~Workshop() {
        std::error_code error; // a leftover is cleaned at the next try
        fs::remove_all(folder, error);
    }
    Workshop(const Workshop&) = delete;
    Workshop& operator=(const Workshop&) = delete;
    [[nodiscard]] fs::path tree() const { return folder / "tree"; }
};

struct Run {
    int code = -1;
    std::string complaints;
};

// Runs a program that may take minutes. `look` is called while it works.
Run run_long(const platform::Command& command, const platform::Cancel& cancel, const std::function<void()>& look) {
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
    while (!cancel.cancelled()) {
        {
            std::unique_lock lock(shared.mutex);
            if (shared.done.wait_for(lock, kLookAgain, [&shared] { return shared.ended; })) break;
        }
        look();
    }
    process.reset(); // after this nobody touches `shared` any more
    return shared.run;
}

std::string reason_of(int curl_code) {
    switch (curl_code) {
    case 5: case 6: case 7: return "There is no way to the internet right now. Check the connection and try again.";
    case 18: case 28: case 52: case 56: return "The connection broke. Try again.";
    case 22: return "The file is not there any more.";
    case 63: return kWrongFile;
    case 23: return "The disk is full or cannot be written.";
    case 35: case 51: case 58: case 60: case 77: return "The other side could not prove who it is, so nothing was downloaded.";
    default: return "The download failed (curl " + std::to_string(curl_code) + ").";
    }
}

fs::path download_place(const Workshop& workshop, std::size_t index) { return workshop.folder / ("file" + std::to_string(index)); }

std::uint64_t size_so_far(const Workshop& workshop, std::size_t count) {
    std::uint64_t out = 0;
    for (std::size_t i = 0; i < count; ++i) {
        std::error_code error; // not begun yet
        const std::uintmax_t size = fs::file_size(download_place(workshop, i), error);
        if (!error) out += size;
    }
    return out;
}

Outcome fetch(const Recipe& recipe, const Workshop& workshop, const platform::Cancel& cancel, const Step& step) {
    // -q: a personal .curlrc could switch off the checks below.
    platform::Command command;
    command.words = {"curl",          "-q",         "--parallel",        "--parallel-max", "6",  "--fail-early", "--fail",       "--location",   "--max-redirs", "5",
                     "--proto",       "=https",     "--proto-redir",     "=https",         "--tlsv1.2", "--connect-timeout", "20", "--speed-limit", "1000", "--speed-time", "30",
                     "--silent",      "--show-error"};
    // A file without an end would fill the disk before its fingerprint is looked at.
    std::uint64_t largest = 0;
    for (std::size_t i = 0; i < recipe.downloads.size(); ++i) {
        command.words.insert(command.words.end(), {"--output", download_place(workshop, i).string(), recipe.downloads[i].url});
        largest = std::max(largest, recipe.downloads[i].bytes);
    }
    command.words.insert(command.words.end(), {"--max-filesize", std::to_string(largest)});
    const std::uint64_t whole = recipe.download_size();
    const auto look = [&] {
        const std::uint64_t part = std::min(size_so_far(workshop, recipe.downloads.size()), whole);
        step(whole < 2 * kMegabyte ? "Downloading" : "Downloading " + std::to_string(part / kMegabyte) + " of " + shown_size(whole));
    };
    step("Downloading");
    if (platform::find_program("curl").empty()) return Outcome::failed("The program curl is needed to download it, and it is not on this computer.");
    const Run run = run_long(command, cancel, look);
    if (cancel.cancelled()) return Outcome::failed("Stopped.");
    return run.code == 0 ? Outcome(platform::Done{}) : Outcome::failed(reason_of(run.code));
}

// Before anything is opened: is this the file Guoi was made for?
bool is_right(const fs::path& file, const std::string& sha256) {
    platform::Command command;
    command.words = {"sha256sum", "--binary", file.string()};
    const platform::Finished finished = platform::run(command, 120);
    return finished.code == 0 && finished.output.substr(0, 64) == sha256;
}

Outcome open_downloads(const Recipe& recipe, const Workshop& workshop, const Step& step) {
    step("Checking");
    for (std::size_t i = 0; i < recipe.downloads.size(); ++i) {
        if (!is_right(download_place(workshop, i), recipe.downloads[i].sha256)) {
            return Outcome::failed(kWrongFile);
        }
    }
    step("Unpacking");
    for (std::size_t i = 0; i < recipe.downloads.size(); ++i) {
        const Download& download = recipe.downloads[i];
        const Outcome done = unpack(download_place(workshop, i), download, workshop.tree() / download.into);
        if (!done) return done;
    }
    return platform::Done{};
}

std::string last_words(const std::string& complaints) {
    const std::size_t end = complaints.find_last_not_of(" \n\r\t");
    if (end == std::string::npos) return {};
    const std::size_t line = complaints.rfind('\n', end);
    return complaints.substr(line == std::string::npos ? 0 : line + 1, std::min<std::size_t>(200, end - (line == std::string::npos ? 0 : line + 1) + 1));
}

// Lets a tool that is on this computer make the server, with everything it
// downloads for that inside the workshop.
Outcome build(const Recipe& recipe, const Workshop& workshop, const platform::Cancel& cancel, const Step& step) {
    const std::string tree = workshop.tree().string();
    platform::Command command;
    for (const std::string& word : recipe.build) command.words.push_back(with_home(word, tree).as_string());
    command.folder = workshop.folder.string();
    command.environment = {{"GOBIN", tree}, {"GOPATH", (workshop.folder / "go").string()}, {"GOCACHE", (workshop.folder / "cache").string()},
                           {"GOFLAGS", "-modcacherw"}, {"GOTOOLCHAIN", "local"}, {"DOTNET_CLI_HOME", workshop.folder.string()},
                           {"NUGET_PACKAGES", (workshop.folder / "packages").string()}, {"DOTNET_CLI_TELEMETRY_OPTOUT", "1"}, {"DOTNET_NOLOGO", "1"}};
    command.nice = 10; // it takes every core there is
    step("Building, this can take a minute");
    if (platform::find_program(command.words.front()).empty()) return Outcome::failed("The program " + command.words.front() + " is needed for it, and it is not on this computer.");
    const Run run = run_long(command, cancel, [] {});
    if (cancel.cancelled()) return Outcome::failed("Stopped.");
    const std::string words = last_words(run.complaints);
    return run.code == 0 ? Outcome(platform::Done{}) : Outcome::failed("It could not be built." + (words.empty() ? "" : " It said: " + words));
}

// Not every archive says that the program in it may run.
void make_runnable(const Recipe& recipe, const fs::path& tree) {
    if (recipe.own.empty() || !recipe.own.front().starts_with("{home}")) return;
    std::error_code error; // it will say so itself when it cannot start
    fs::permissions(with_home(recipe.own.front(), tree.string()).as_string(), fs::perms::owner_exec, fs::perm_options::add, error);
}

// "gopls-0.19.0" next to "gopls-0.20.0".
void remove_other_versions(const Recipe& recipe, const fs::path& home) {
    std::error_code error; // they only take room
    for (const fs::directory_entry& entry : fs::directory_iterator(home.parent_path(), error)) {
        const std::string name = entry.path().filename().string();
        const std::string start = recipe.home + "-";
        const bool version = name.starts_with(start) && name.size() > start.size() && std::isdigit(static_cast<unsigned char>(name[start.size()])) != 0;
        if (version && entry.path() != home) fs::remove_all(entry.path(), error);
    }
}

} // namespace

std::string shown_size(std::uint64_t bytes) {
    if (bytes < kMegabyte) return std::to_string(std::max<std::uint64_t>(1, bytes / 1000)) + " KB";
    return std::to_string((bytes + kMegabyte / 2) / kMegabyte) + " MB";
}

platform::Result<platform::Done> install(const Recipe& recipe, const fs::path& home, const platform::Cancel& cancel, const Step& step) {
    const Workshop workshop(home);
    if (!recipe.downloads.empty()) {
        if (const Outcome done = fetch(recipe, workshop, cancel, step); !done) return done;
        if (const Outcome done = open_downloads(recipe, workshop, step); !done) return done;
    }
    if (!recipe.build.empty()) {
        if (const Outcome done = build(recipe, workshop, cancel, step); !done) return done;
    }
    if (!stays_in_place(workshop.tree())) return Outcome::failed("What arrived points to places outside its folder, so it was thrown away.");
    if (cancel.cancelled()) return Outcome::failed("Stopped.");
    make_runnable(recipe, workshop.tree());
    std::error_code error;
    fs::remove_all(home, error);
    fs::rename(workshop.tree(), home, error);
    if (error) return Outcome::failed("It could not be put in place: " + error.message() + ".");
    remove_other_versions(recipe, home);
    return platform::Done{};
}

platform::Result<platform::Done> uninstall(const Recipe& recipe, const fs::path& home) {
    std::error_code error;
    fs::remove_all(home, error);
    if (error) return Outcome::failed("It could not be removed: " + error.message() + ".");
    remove_other_versions(recipe, home);
    return platform::Done{};
}

} // namespace guoi::lsp
