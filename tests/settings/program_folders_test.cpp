#include "platform/shell.hpp"

#include "own_folder.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

using namespace guoi;

namespace {

// As when the desktop starts the app: no terminal, and a shell that knows one
// folder more.
class StartedByDesktop {
public:
    explicit StartedByDesktop(const std::string& more) : m_input(::dup(STDIN_FILENO)) {
        const int nothing = ::open("/dev/null", O_RDONLY);
        ::dup2(nothing, STDIN_FILENO);
        ::close(nothing);
        const char* shell = std::getenv("SHELL");
        m_shell = shell ? shell : "";
        m_script = std::filesystem::temp_directory_path() / ("guoi-folders-shell-" + std::to_string(::getpid()));
        std::ofstream(m_script) << "#!/bin/sh\nPATH=\"" << more << ":$PATH\" exec sh -c \"$4\"\n";
        std::filesystem::permissions(m_script, std::filesystem::perms::owner_all);
        ::setenv("SHELL", m_script.c_str(), 1);
        platform::set_program_folders({});
    }
    ~StartedByDesktop() {
        platform::set_program_folders({});
        ::setenv("SHELL", m_shell.c_str(), 1);
        std::filesystem::remove(m_script);
        ::dup2(m_input, STDIN_FILENO);
        ::close(m_input);
    }
    StartedByDesktop(const StartedByDesktop&) = delete;
    StartedByDesktop& operator=(const StartedByDesktop&) = delete;

private:
    int m_input;
    std::string m_shell;
    std::filesystem::path m_script;
};

} // namespace

TEST_CASE("the folders of the shell are used, and known at once the next time") {
    const test::OwnFolder folder;
    {
        const StartedByDesktop start("/my/tools");
        settings::learn_program_folders();
        platform::settle();
        CHECK(platform::program_folders().starts_with("/my/tools:"));
    }
    CHECK_FALSE(platform::program_folders().starts_with("/my/tools:"));
    const StartedByDesktop again("/my/new/tools");
    settings::learn_program_folders();
    CHECK(platform::program_folders().starts_with("/my/tools:"));
    platform::settle();
    CHECK(platform::program_folders().starts_with("/my/new/tools:"));
    settings::finish();
    CHECK(test::OwnFolder::get(folder.state_file()).find("/my/new/tools:") != std::string::npos);
}
