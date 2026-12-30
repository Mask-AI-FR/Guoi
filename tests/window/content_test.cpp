#include "window/content.hpp"

#include "platform/files.hpp"
#include "window/temporary_folder.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <variant>

using namespace guoi::window;
using guoi::test::TemporaryFolder;

TEST_CASE("a text file is read with its line endings") {
    const TemporaryFolder folder;
    const Content content = read_content(folder.write("a.txt", "one\r\ntwo\r\n"));
    REQUIRE(std::holds_alternative<TextContent>(content));
    CHECK(std::get<TextContent>(content).loaded.text.str() == "one\ntwo\n");
    CHECK(std::get<TextContent>(content).loaded.format.line_ending == guoi::text::LineEnding::crlf);
    CHECK(std::get<TextContent>(content).stamp != 0);
}

TEST_CASE("a picture is known by what is in it, not by its name") {
    const TemporaryFolder folder;
    // The smallest picture there is: one black point.
    const std::string point("GIF89a\1\0\1\0\x80\0\0\0\0\0\xff\xff\xff!\xf9\4\1\0\0\0\0,\0\0\0\0\1\0\1\0\0\2\2D\1\0;", 43);
    const Content picture = read_content(folder.write("photo.txt", point));
    REQUIRE(std::holds_alternative<PictureContent>(picture));
    CHECK(std::get<PictureContent>(picture).width == 1);
    CHECK(std::holds_alternative<OtherContent>(read_content(folder.write("half.png", std::string("\x89PNG\r\n\x1a\n\0\0", 10)))));
    CHECK(std::holds_alternative<TextContent>(read_content(folder.write("words.png", "just words"))));
}

TEST_CASE("a WebP picture that cannot be shown is not called damaged") {
    const TemporaryFolder folder;
    const std::string start("RIFF\x1a\0\0\0WEBPVP8L", 16);
    const Content content = read_content(folder.write("shop.webp", start));
    REQUIRE(std::holds_alternative<OtherContent>(content));
    CHECK(std::get<OtherContent>(content).kind == "Picture of a kind Guoi cannot show");
}

TEST_CASE("other files say what they are") {
    const TemporaryFolder folder;
    const std::string bytes("%PDF-1.7\0\0\1\2", 12);
    const Content content = read_content(folder.write("bill.PDF", bytes));
    REQUIRE(std::holds_alternative<OtherContent>(content));
    CHECK(std::get<OtherContent>(content).kind == "PDF document");
    CHECK(std::get<OtherContent>(content).size == bytes.size());
}

TEST_CASE("a name that nothing has yet is free, but not in a folder that is not there") {
    const TemporaryFolder folder;
    const Content nothing = read_content(folder.path() + "/new.py");
    REQUIRE(std::holds_alternative<NoContent>(nothing));
    CHECK(std::get<NoContent>(nothing).free);
    CHECK_FALSE(std::get<NoContent>(read_content(folder.path() + "/nowhere/new.py")).free);
    CHECK_FALSE(std::get<NoContent>(read_content(folder.path())).free); // a folder has it
}

TEST_CASE("a big file is not read before somebody says so") {
    const TemporaryFolder folder;
    const std::string path = folder.write("big.txt", std::string(2000, 'x'));
    REQUIRE(std::holds_alternative<BigContent>(read_content(path, 1000)));
    CHECK(std::get<BigContent>(read_content(path, 1000)).size == 2000);
    CHECK(std::holds_alternative<TextContent>(read_content(path, 3000)));
}

TEST_CASE("a file that is too big for Guoi gives a reason, not a question") {
    const TemporaryFolder folder;
    const std::string path = folder.write("huge.txt", "");
    std::filesystem::resize_file(path, guoi::platform::kLargestFile + 1); // takes no place on the disk
    const Content content = read_content(path);
    REQUIRE(std::holds_alternative<NoContent>(content));
    CHECK(std::get<NoContent>(content).reason == "This file is too big to open");
}

TEST_CASE("a folder or a missing file gives a reason") {
    const TemporaryFolder folder;
    CHECK(std::get<NoContent>(read_content(folder.path())).reason == "This is a folder");
    CHECK_FALSE(std::get<NoContent>(read_content(folder.path() + "/nothing")).reason.empty());
}

TEST_CASE("sizes are short and easy to read") {
    CHECK(shown_size(940) == "940 bytes");
    CHECK(shown_size(9'400'000) == "9.4 MB");
    CHECK(shown_size(94'000'000) == "94 MB");
}
