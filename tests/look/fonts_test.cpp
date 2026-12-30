#include "look/fonts.hpp"

#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <unistd.h>

using namespace guoi;

namespace {

// Another fc-match in front of the real one, so the fonts of the computer
// that runs the tests do not matter.
class OwnFontList {
public:
    explicit OwnFontList(const std::string& body) : m_before(std::getenv("PATH")) {
        m_folder = std::filesystem::temp_directory_path() / ("guoi-fonts-" + std::to_string(::getpid()));
        std::filesystem::create_directories(m_folder);
        std::ofstream(m_folder / "fc-match") << "#!/bin/sh\nfor kind; do :; done\n" << body << "\n";
        std::filesystem::permissions(m_folder / "fc-match", std::filesystem::perms::owner_all);
        ::setenv("PATH", (m_folder.string() + ":" + m_before).c_str(), 1);
    }
    ~OwnFontList() {
        ::setenv("PATH", m_before.c_str(), 1);
        std::filesystem::remove_all(m_folder);
    }
    OwnFontList(const OwnFontList&) = delete;
    OwnFontList& operator=(const OwnFontList&) = delete;

private:
    std::filesystem::path m_folder;
    std::string m_before;
};

} // namespace

TEST_CASE("fonts for other signs: those for code first, each file once") {
    const OwnFontList list(R"(case $kind in
monospace) echo /f/mono.ttf; echo /f/signs.otf ;;
sans-serif) echo /f/sans.ttf; echo /f/signs.otf ;;
emoji) echo /f/emoji.ttf ;;
esac)");
    CHECK(look::fonts_of_this_computer() == std::vector<std::string>{"/f/mono.ttf", "/f/signs.otf", "/f/sans.ttf", "/f/emoji.ttf"});
}

TEST_CASE("a computer that can not list its fonts gives none") {
    const OwnFontList broken("echo 'Fontconfig error: no such thing'; exit 1");
    CHECK(look::fonts_of_this_computer().empty());
}

TEST_CASE("no code can run from the stack") {
    // One library that does not forbid it is enough to allow it for the whole
    // app, and bamboui with the fonts inside it was such a one (cmake/Bamboui.cmake).
    std::ifstream map("/proc/self/maps");
    int stacks = 0;
    for (std::string line; std::getline(map, line);) {
        if (!line.ends_with("[stack]")) continue;
        ++stacks;
        CHECK_MESSAGE(line.find(" rw-p ") != std::string::npos, line);
    }
    CHECK(stacks == 1);
}
