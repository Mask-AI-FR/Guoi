#include "look/fonts.hpp"

#include "look/tokens.hpp"
#include "support/stage.hpp"

#include <bamboo/components/text/TextApi.hpp>
#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include <sys/inotify.h>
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

// The only other font there is, and whether somebody opened it. No font has to
// be in it: who looks for a sign opens it before that is clear.
class OnlyOtherFont {
public:
    OnlyOtherFont() : m_file(std::filesystem::temp_directory_path() / ("guoi-font-" + std::to_string(::getpid()) + ".ttf")), m_news(::inotify_init1(IN_NONBLOCK | IN_CLOEXEC)) {
        std::ofstream(m_file) << "not a font";
        ::inotify_add_watch(m_news, m_file.c_str(), IN_OPEN);
        bamboo::txt::api::set_fallback_fonts({m_file.string()});
    }
    ~OnlyOtherFont() {
        bamboo::txt::api::set_fallback_fonts({});
        ::close(m_news);
        std::filesystem::remove(m_file);
    }
    OnlyOtherFont(const OnlyOtherFont&) = delete;
    OnlyOtherFont& operator=(const OnlyOtherFont&) = delete;

    bool was_opened() {
        char news[1024];
        return ::read(m_news, news, sizeof news) > 0;
    }

private:
    std::filesystem::path m_file;
    int m_news;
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

TEST_CASE("the numbers beside the code open no other font, a sign that needs one does") {
    OnlyOtherFont font;
    std::string words = "  1\n  2\n  3";
    test::Stage stage([&words](bamboo::Ui&) {
        bamboo::Element text = bamboo::text(words).font_family(look::kCodeFont).cell_grid(8).text_wrap(bamboo::TextWrap::NoWrap);
        return bamboo::div().size_full().child(std::move(text));
    });
    if (!stage.works()) return;
    CHECK_FALSE(font.was_opened());
    words = "\u9EB5";
    stage.draw();
    CHECK(font.was_opened());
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
