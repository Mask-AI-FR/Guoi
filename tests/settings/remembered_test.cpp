#include "own_folder.hpp"

#include <string>
#include <vector>

using namespace guoi;
using Folders = std::vector<std::string>;

TEST_CASE("sizes and folders are remembered") {
    const test::OwnFolder folder;
    settings::remembered().width = 1500;
    settings::remembered().maximized = true;
    settings::remembered().folders = {"/a", "/b"};
    settings::save_remembered();
    settings::finish();
    const std::string text = test::OwnFolder::get(folder.state_file());
    CHECK(text.find("1500") != std::string::npos);
    CHECK(text.find("\"/b\"") != std::string::npos);
    CHECK(text.find("\"maximized\": true") != std::string::npos);
    // Which projects somebody works on is nobody else's business.
    CHECK(std::filesystem::status(folder.state_file()).permissions() == std::filesystem::perms(0600));
}

TEST_CASE("a window that was left big comes back big") {
    const test::OwnFolder folder;
    CHECK_FALSE(settings::remembered().maximized);
    const test::OwnFolder other;
    test::OwnFolder::put(other.state_file(), R"({"width": 1000, "maximized": true})");
    CHECK(settings::remembered().maximized);
    CHECK(settings::remembered().width == 1000);
}

TEST_CASE("numbers that would hide the window are not used") {
    const test::OwnFolder folder;
    test::OwnFolder::put(folder.state_file(), R"({"width": 3, "height": 9e9, "side_width": "wide", "panel_height": -5})");
    CHECK(settings::remembered().width == 480);
    CHECK(settings::remembered().height == 16000);
    CHECK(settings::remembered().side_width == 240);
    CHECK(settings::remembered().panel_height == 80);
}

TEST_CASE("one or two columns for differences is remembered, and two is the start") {
    {
        const test::OwnFolder folder;
        CHECK(settings::remembered().changes_side_by_side);
        settings::remembered().changes_side_by_side = false;
        settings::save_remembered();
        settings::finish();
        CHECK(test::OwnFolder::get(folder.state_file()).find("\"changes_side_by_side\": false") != std::string::npos);
    }
    const test::OwnFolder folder;
    test::OwnFolder::put(folder.state_file(), R"({"changes_side_by_side": false})");
    CHECK_FALSE(settings::remembered().changes_side_by_side);
}

TEST_CASE("what Guoi has spoken of once is remembered") {
    {
        const test::OwnFolder folder;
        CHECK(settings::remembered().invited.empty());
        settings::remembered().invited = {"python-helper"};
        settings::save_remembered();
        settings::finish();
        CHECK(test::OwnFolder::get(folder.state_file()).find("python-helper") != std::string::npos);
    }
    const test::OwnFolder folder;
    test::OwnFolder::put(folder.state_file(), R"({"invited": ["python-helper", 3]})");
    CHECK(settings::remembered().invited == std::vector<std::string>{"python-helper"});
}

TEST_CASE("two windows do not forget each other's folders") {
    const test::OwnFolder folder;
    test::OwnFolder::put(folder.state_file(), R"({"folders": ["/a", "/b"]})");
    CHECK(settings::remembered().folders == Folders{"/a", "/b"});
    // The other window opened /c; this one opens /d and takes /a out.
    test::OwnFolder::put(folder.state_file(), R"({"folders": ["/c", "/a", "/b"]})");
    settings::remembered().folders = {"/d", "/b"};
    settings::save_remembered();
    CHECK(settings::remembered().folders == Folders{"/d", "/b", "/c"});
}

TEST_CASE("what one window spoke of, no other window forgets") {
    const test::OwnFolder folder;
    CHECK(settings::remembered().invited.empty());
    test::OwnFolder::put(folder.state_file(), R"({"invited": ["python-helper"]})");
    settings::remembered().invited = {"lua-helper"};
    settings::save_remembered();
    settings::finish();
    CHECK(settings::remembered().invited == std::vector<std::string>{"lua-helper", "python-helper"});
    CHECK(test::OwnFolder::get(folder.state_file()).find("python-helper") != std::string::npos);
}
