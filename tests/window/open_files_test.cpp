#include "platform/files.hpp"
#include "window/desk.hpp"

#include <filesystem>

using guoi::test::Desk;
using guoi::window::TextFile;
namespace platform = guoi::platform;
using Names = std::vector<std::string>;

TEST_CASE("clicking through files does not leave a row of tabs") {
    Desk desk;
    desk.open(desk.folder.write("a.txt", "a"), true);
    desk.open(desk.folder.write("b.txt", "b"), true);
    TextFile& last = desk.open(desk.folder.write("c.txt", "c"), true);
    CHECK(desk.tab_names() == Names{"c.txt"});
    Desk::type(last, "x");
    desk.open(desk.folder.path() + "/a.txt", true);
    CHECK(desk.tab_names() == Names{"c.txt", "a.txt"});
}

TEST_CASE("two files with the same name show their folder") {
    Desk desk;
    desk.open(desk.folder.write("shop/index.ts", ""));
    desk.open(desk.folder.write("site/index.ts", ""));
    CHECK(desk.tab_names() == Names{"index.ts shop", "index.ts site"});
}

TEST_CASE("a file that cannot be read says so and opens nothing") {
    Desk desk;
    desk.files.open(desk.folder.path() + "/nothing.txt");
    platform::settle();
    CHECK(desk.tab_names().empty());
    REQUIRE(desk.messages.size() == 1);
    CHECK(desk.messages[0].starts_with("Could not open nothing.txt"));
}

TEST_CASE("a double click on a file that is slow to read opens one tab, and it stays") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "a");
    desk.files.open(path, {.guest = true});
    desk.files.open(path);
    desk.let_time_pass(); // longer than anybody waits without a sign
    CHECK(desk.tab_names() == Names{"a.txt"});
    REQUIRE(desk.files.current_text());
    CHECK(desk.files.current_text()->text().str() == "a");
    desk.open(desk.folder.write("b.txt", "b"), true);
    CHECK(desk.tab_names() == Names{"a.txt", "b.txt"});
}

TEST_CASE("a name from the command line that is not there yet begins that file") {
    Desk desk;
    const std::string path = desk.folder.path() + "/hello.py";
    desk.files.open(path, {.make = true});
    platform::settle();
    REQUIRE(desk.files.current_text());
    TextFile& file = *desk.files.current_text();
    CHECK(desk.messages.empty());
    CHECK(file.language().id == "python");
    CHECK_FALSE(file.unsaved()); // nothing to lose, so closing asks nothing
    desk.look_at_disk();
    desk.let_time_pass();
    CHECK_FALSE(file.gone());
    CHECK_FALSE(std::filesystem::exists(path));
    Desk::type(file, "print(1)");
    CHECK(desk.save(file));
    CHECK(desk.folder.read("hello.py") == "print(1)");
}

TEST_CASE("the file asked for last is on screen") {
    Desk desk;
    desk.files.open(desk.folder.write("a.txt", std::string(2'000'000, 'a')));
    desk.files.open(desk.folder.write("b.txt", "b"));
    platform::settle();
    REQUIRE(desk.files.current_text());
    CHECK(desk.files.current_text()->text().str() == "b");
    CHECK(desk.tab_names().size() == 2);
}

TEST_CASE("a renamed folder takes its open files along") {
    Desk desk;
    TextFile& file = desk.open(desk.folder.write("old/a.py", "one"));
    Desk::type(file, "x");
    std::filesystem::rename(desk.folder.path() + "/old", desk.folder.path() + "/new");
    desk.files.moved(desk.folder.path() + "/old", desk.folder.path() + "/new");
    CHECK(file.path() == desk.folder.path() + "/new/a.py");
    CHECK(desk.typed.back() == file.path());
    CHECK(file.unsaved());
    CHECK(desk.save(file));
    CHECK(desk.folder.read("new/a.py") == "xone");
}

TEST_CASE("a closed tab comes back at the same place") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\ntwo\n");
    desk.open(path).go_to({{1, 1}, {1, 1}});
    desk.files.close(desk.files.tabs().current()->id);
    CHECK(desk.tab_names().empty());
    desk.files.reopen();
    platform::settle();
    REQUIRE(desk.files.current_text());
    CHECK(desk.files.current_text()->view().caret() == guoi::text::Position{1, 1});
}

TEST_CASE("the tabs of the last time are read when they are looked at") {
    Desk desk;
    std::vector<guoi::window::Tab> tabs(2);
    tabs[0].path = desk.folder.write("a.txt", "a");
    tabs[1].path = desk.folder.write("b.txt", "one\ntwo");
    tabs[1].at = {{1, 0}, {1, 3}};
    desk.files.restore(std::move(tabs), 1);
    platform::settle();
    CHECK(desk.files.texts().size() == 1);
    CHECK(desk.files.current_text()->view().selected_text() == "two");
    desk.files.show(desk.files.tabs().all()[0].id);
    platform::settle();
    CHECK(desk.files.texts().size() == 2);
}

TEST_CASE("closing unsaved texts asks first") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    TextFile& file = desk.open(path);
    desk.open(desk.folder.write("b.txt", ""));
    Desk::type(file, "mine ");
    int left = 0;
    desk.closing.leave([&left] { ++left; });
    CHECK(left == 0);
    REQUIRE(desk.questions.size() == 1);
    CHECK(desk.questions[0].title == "Save a.txt?");

    SUBCASE("save") {
        desk.answer("Save");
        CHECK(left == 1);
        CHECK(desk.folder.read("a.txt") == "mine one\n");
    }
    SUBCASE("do not save") {
        desk.answer("Do not save");
        CHECK(left == 1);
        CHECK(desk.folder.read("a.txt") == "one\n");
    }
    SUBCASE("cancel") {
        desk.answer("Cancel");
        CHECK(left == 0);
        CHECK(desk.tab_names().size() == 2);
        CHECK(file.unsaved());
    }
}

TEST_CASE("an empty new text goes without a question") {
    Desk desk;
    desk.files.open_new();
    desk.closing.close({desk.files.tabs().current()->id});
    CHECK(desk.questions.empty());
    CHECK(desk.tab_names().empty());
}

TEST_CASE("a text from a run that ended badly comes back unsaved") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    guoi::window::TextContent content;
    content.loaded.text = guoi::text::Text("one and more\n");
    content.stamp = platform::stamp(path);
    desk.files.bring_back(path, {}, content);
    TextFile* file = desk.files.current_text();
    REQUIRE(file);
    CHECK(file->unsaved());
    CHECK(desk.save(*file));
    CHECK(desk.folder.read("a.txt") == "one and more\n");
}

// Two windows had it open when the power went, or it was left for the next time.
TEST_CASE("two rescued texts of one file both come back") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    for (const char* words : {"one, older words\n", "one, newer words\n"}) {
        guoi::window::TextContent content;
        content.loaded.text = guoi::text::Text(words);
        content.stamp = platform::stamp(path);
        desk.files.bring_back(path, {}, content);
    }
    std::vector<std::string> found;
    for (const TextFile* file : desk.files.texts()) found.push_back(file->text().str());
    std::ranges::sort(found);
    CHECK(found == std::vector<std::string>{"one, newer words\n", "one, older words\n"});
    CHECK(desk.folder.read("a.txt") == "one\n");
}

// Between the crash and the next start, or while the window was open before it.
TEST_CASE("rescued words stay when another program has changed the file") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    guoi::window::TextContent content;
    content.loaded.text = guoi::text::Text("one and more\n");
    content.stamp = platform::stamp(path);
    desk.folder.write("a.txt", "theirs\n");
    desk.files.bring_back(path, {}, content);
    desk.look_at_disk();
    TextFile& file = *desk.files.text_of(path);
    CHECK(file.text().str() == "one and more\n");
    CHECK_FALSE(desk.save(file)); // it asks which text to keep
    CHECK(desk.folder.read("a.txt") == "theirs\n");
    desk.answer("Keep mine");
    CHECK(desk.folder.read("a.txt") == "one and more\n");
}

TEST_CASE("looking at the next file keeps the tab of one that was deleted on disk") {
    Desk desk;
    const std::string only = desk.folder.write("only.txt", "the only copy\n");
    const std::string next = desk.folder.write("next.txt", "next\n");
    desk.open(only, true);
    std::filesystem::remove(only);
    desk.look_at_disk();
    desk.let_time_pass();
    REQUIRE(desk.files.text_of(only)->gone());
    desk.open(next, true);
    CHECK(desk.tab_names() == Names{"only.txt", "next.txt"});
}

TEST_CASE("rescued words stay when the file is read a moment later") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    std::vector<guoi::window::Tab> tabs(1);
    tabs.front().path = path;
    desk.files.restore(std::move(tabs), 0); // the disk is asked for it now
    guoi::window::TextContent content;
    content.loaded.text = guoi::text::Text("one and more\n");
    desk.files.bring_back(path, {}, content);
    platform::settle();
    REQUIRE(desk.files.text_of(path));
    CHECK(desk.files.text_of(path)->text().str() == "one and more\n");
}
