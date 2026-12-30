#include "platform/files.hpp"
#include "platform/process.hpp"
#include "window/window.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string_view>
#include <system_error>

namespace {

constexpr std::string_view kHelp =
    "Guoi, a light code editor\n"
    "\n"
    "  guoi                 the last folder, or the welcome page\n"
    "  guoi <folder>        open a folder\n"
    "  guoi <file>[:line]   open a file, or begin a new one\n"
    "  guoi --new           an empty window\n"
    "  guoi --version       show the version\n";

} // namespace

int main(int count, char** words) {
    guoi::platform::keep_environment(); // before the first thread starts
    guoi::window::Start start;
    for (int i = 1; i < count; ++i) {
        const std::string_view word = words[i];
        if (word == "--help" || word == "-h") return std::fputs(kHelp.data(), stdout), 0;
        if (word == "--version") return std::puts("Guoi " GUOI_VERSION), 0;
        if (word == "--new") {
            start.empty = true;
            continue;
        }
        std::error_code error;
        if (std::filesystem::is_directory(word, error)) start.folder = std::filesystem::absolute(word, error).lexically_normal().string();
        else start.files.emplace_back(word);
    }
    const int result = guoi::window::run(start);
    // Helper threads may still read a file or an answer of Git; they only end
    // with the program. A plain return would first take apart the lists they
    // are reading. All that had to be finished is finished by now.
    std::fflush(nullptr);
    std::_Exit(result);
}
