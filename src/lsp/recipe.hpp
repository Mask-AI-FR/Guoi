// The language servers Guoi knows, read from languages/servers.json: where one
// may be found on this computer, how it is started, what it should be told,
// and how to get it. Adding a server means adding an entry there.
#pragma once

#include "json/json.hpp"
#include "syntax/language.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace guoi::lsp {

// One file from the internet. It is used only when its fingerprint is right.
struct Download {
    enum class Pack : std::uint8_t { none, gzip, tar, zip };
    std::string url;
    std::string sha256;
    std::uint64_t bytes = 0;
    Pack pack = Pack::none;
    std::string into; // the folder it is unpacked into, or the file it becomes
    int strip = 0;    // outer folders of the archive that are left away
};

// A program that has to be on the computer already.
struct Need {
    std::string program; // "node"
    int version = 0;     // the oldest one that will do, 0 when any will
};

struct Recipe {
    std::string id;   // "pyright"
    std::string name; // "Pyright"
    std::vector<std::string> languages; // ids
    std::vector<std::string> program;   // what may be in PATH, with its arguments
    std::vector<std::string> own;       // the same for the copy Guoi installed
    std::vector<std::string> roots;     // files that show where a project begins
    json::Value options;                // sent once, at the start
    json::Value settings;               // sent when the server asks for them
    std::string runs; // what of a project it runs, such as "build.rs"; it starts only in trusted folders then

    std::string version;
    std::string from; // "github.com", for people
    std::string note; // what somebody should know before Install
    std::string home; // the start of the name of its folder; servers that come together share one
    std::vector<Need> needs; // for its installation or for its own work
    std::vector<Download> downloads;
    std::vector<std::string> build; // a command that makes it, instead of downloads
    std::string elsewhere; // when Guoi cannot get it: one sentence that says who can

    [[nodiscard]] bool can_install() const { return !downloads.empty() || !build.empty(); }
    [[nodiscard]] std::uint64_t download_size() const;
};

// Entries that make no sense are left out.
[[nodiscard]] std::vector<Recipe> read_recipes(const std::filesystem::path& file);
// Those that come with Guoi, read once.
[[nodiscard]] const std::vector<Recipe>& recipes();
[[nodiscard]] const Recipe* recipe_for(const std::vector<Recipe>& all, const syntax::Language& language);

// For every program this part starts. The .NET that comes from its maker reports
// each start over the internet, also when it is only asked for its version.
inline constexpr std::pair<const char*, const char*> kNoReports{"DOTNET_CLI_TELEMETRY_OPTOUT", "1"};

// The first program that is not here or too old, for people: "Java 21 or newer".
// Empty when all is well. Starts the programs to ask them for their version.
[[nodiscard]] std::string missing_need(const Recipe& recipe);

// How to start one that is on this computer.
struct Launch {
    std::vector<std::string> words;
    std::string home; // the folder of our own copy, empty for one in PATH
};
// Our own copy first: somebody chose it here. A program inside `project` is
// never taken, because the project may come from a stranger.
[[nodiscard]] std::optional<Launch> find_server(const Recipe& recipe, const std::filesystem::path& project);
[[nodiscard]] std::filesystem::path home_of(const Recipe& recipe);
// "{home}" stands for the folder of our own copy, in arguments and settings.
[[nodiscard]] json::Value with_home(const json::Value& value, const std::string& home);

} // namespace guoi::lsp
