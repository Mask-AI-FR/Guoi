#include "platform/files.hpp"
#include "window/desk.hpp"

#include <sys/stat.h>
#include <unistd.h>

#include <filesystem>
#include <iterator>
#include <stop_token>
#include <thread>

using guoi::test::Desk;
using guoi::window::TextFile;
namespace text = guoi::text;
namespace platform = guoi::platform;

TEST_CASE("a file is opened, changed and saved with its encoding and line endings") {
    Desk desk;
    const std::string path = desk.folder.write("menu.txt", "caf\xe9\r\nth\xe9\r\n");
    TextFile& file = desk.open(path);
    CHECK_FALSE(file.unsaved());
    file.go_to({{1, 4}, {1, 4}});
    Desk::type(file, " vert");
    CHECK(file.unsaved());
    CHECK(desk.save(file));
    CHECK_FALSE(file.unsaved());
    CHECK(desk.folder.read("menu.txt") == "caf\xe9\r\nth\xe9 vert\r\n");
}

TEST_CASE("nothing is written when nothing changed") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    TextFile& file = desk.open(path);
    const std::uint64_t before = platform::stamp(path);
    CHECK(desk.save(file));
    CHECK(platform::stamp(path) == before);
}

TEST_CASE("saving makes a file that was only begun, even while nothing is in it") {
    Desk desk;
    const std::string path = desk.folder.path() + "/notes.txt";
    desk.files.open(path, {.make = true});
    platform::settle();
    REQUIRE(desk.files.current_text());
    TextFile& file = *desk.files.current_text();
    CHECK(desk.save(file));
    CHECK(std::filesystem::exists(path));
    CHECK_FALSE(file.unsaved());
}

TEST_CASE("a new text asks where it should go and then has that name") {
    Desk desk;
    desk.files.open_new();
    TextFile& file = *desk.files.current_text();
    Desk::type(file, "print(1)\n");
    CHECK(desk.tab_names() == std::vector<std::string>{"New file"});
    CHECK_FALSE(desk.save(file)); // nobody answered
    CHECK(file.unsaved());
    desk.place_for_new = desk.folder.path() + "/first.py";
    CHECK(desk.save(file));
    CHECK(desk.folder.read("first.py") == "print(1)\n");
    CHECK(desk.tab_names() == std::vector<std::string>{"first.py"});
    CHECK(file.language().id == guoi::syntax::language_for("first.py").id);
    CHECK_FALSE(file.unsaved());
}

TEST_CASE("a text that takes the place of an open file leaves one tab") {
    Desk desk;
    const std::string path = desk.folder.write("notes.txt", "old\n");
    desk.open(path);
    desk.files.open_new();
    TextFile& fresh = *desk.files.current_text();
    Desk::type(fresh, "new\n");
    desk.place_for_new = path;
    CHECK(desk.save(fresh));
    CHECK(desk.folder.read("notes.txt") == "new\n");
    CHECK(desk.tab_names() == std::vector<std::string>{"notes.txt"});
}

TEST_CASE("words nobody saved stay when another text takes the place of their file") {
    Desk desk;
    const std::string path = desk.folder.write("notes.py", "old\n");
    TextFile& notes = desk.open(path);
    Desk::type(notes, "unsaved ");
    desk.files.open_new();
    TextFile& fresh = *desk.files.current_text();
    Desk::type(fresh, "new\n");
    desk.place_for_new = path;
    desk.typed.clear();
    CHECK(desk.save(fresh));
    CHECK(desk.folder.read("notes.py") == "new\n");
    CHECK(desk.tab_names() == std::vector<std::string>{"notes.py, another text", "notes.py"});
    CHECK(notes.text().str() == "unsaved old\n");
    CHECK(notes.language().id == "python");
    CHECK(desk.typed == std::vector<std::string>{""}); // what is kept for a crash no longer names the file

    // It has no file now, so saving asks where it should go.
    CHECK(notes.unsaved());
    desk.place_for_new = desk.folder.path() + "/both.py";
    CHECK(desk.save(notes));
    CHECK(desk.folder.read("both.py") == "unsaved old\n");
    CHECK(desk.folder.read("notes.py") == "new\n");
}

TEST_CASE("a file somebody else changed is never overwritten without asking") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    TextFile& file = desk.open(path);
    Desk::type(file, "mine ");
    desk.folder.write("a.txt", "theirs\n");
    CHECK_FALSE(desk.save(file));
    CHECK(desk.folder.read("a.txt") == "theirs\n");
    CHECK(file.unsaved());

    SUBCASE("keep mine") {
        desk.answer("Keep mine");
        CHECK(desk.folder.read("a.txt") == "mine one\n");
        CHECK_FALSE(file.unsaved());
    }
    SUBCASE("take the one on disk") {
        desk.answer("Take the one on disk");
        CHECK(file.text().str() == "theirs\n");
        CHECK_FALSE(file.unsaved());
        CHECK(desk.folder.read("a.txt") == "theirs\n");
        // The words that went are one step away.
        file.document().undo();
        CHECK(file.text().str() == "mine one\n");
    }
}

// The question comes a moment after Ctrl+S, and nobody stops typing for it.
TEST_CASE("words typed before the question was answered go to the disk too") {
    Desk desk;
    TextFile& file = desk.open(desk.folder.write("menu.txt", "caf\xe9\n"));

    SUBCASE("somebody else changed the file") {
        Desk::type(file, "mine ");
        desk.folder.write("menu.txt", "theirs\n");
        desk.saver.save(file);
        Desk::type(file, "and more ");
        platform::settle();
        desk.answer("Keep mine");
        CHECK(desk.folder.read("menu.txt") == "mine and more caf\xe9\n");
    }
    SUBCASE("a sign has no place in the encoding") {
        Desk::type(file, "日 ");
        desk.saver.save(file);
        Desk::type(file, "and more ");
        platform::settle();
        desk.answer("Save as UTF-8");
        CHECK(desk.folder.read("menu.txt") == "日 and more café\n");
    }
    CHECK_FALSE(file.unsaved());
}

TEST_CASE("what could not be saved stays when the disk is looked at again") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    TextFile& file = desk.open(path);
    Desk::type(file, "mine ");
    desk.folder.write("a.txt", "theirs\n");
    CHECK_FALSE(desk.save(file)); // the question is on screen, nobody answered yet
    desk.look_at_disk();
    CHECK(file.text().str() == "mine one\n");
    CHECK(file.unsaved());
    desk.answer("Keep mine");
    CHECK(desk.folder.read("a.txt") == "mine one\n");
    // From here on it is a text like any other: a change on disk is taken in.
    desk.folder.write("a.txt", "theirs again\n");
    desk.look_at_disk();
    CHECK(file.text().str() == "theirs again\n");
}

TEST_CASE("signs an encoding does not have are not lost without asking") {
    Desk desk;
    const std::string path = desk.folder.write("menu.txt", "caf\xe9\n");
    TextFile& file = desk.open(path);
    Desk::type(file, "日 ");
    CHECK_FALSE(desk.save(file));
    CHECK(desk.folder.read("menu.txt") == "caf\xe9\n");
    desk.answer("Save as UTF-8");
    CHECK(desk.folder.read("menu.txt") == "日 café\n");
    CHECK_FALSE(file.unsaved());
}

TEST_CASE("a file that may not be written keeps its text open") {
    if (::geteuid() == 0) return; // root may write everywhere
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    TextFile& file = desk.open(path);
    Desk::type(file, "mine ");
    ::chmod(path.c_str(), 0400);
    CHECK_FALSE(desk.save(file));
    CHECK(desk.folder.read("a.txt") == "one\n");
    CHECK(file.unsaved());
    CHECK(file.text().str() == "mine one\n");
    REQUIRE(desk.messages.size() == 1);
    CHECK(desk.messages[0].starts_with("Could not save a.txt. "));
}

TEST_CASE("a text nobody touched follows the disk") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\ntwo\nthree\n");
    TextFile& file = desk.open(path);
    file.go_to({{2, 2}, {2, 2}});
    desk.folder.write("a.txt", "one\ntwo and a half\nthree\n");
    desk.look_at_disk();
    CHECK(file.text().str() == "one\ntwo and a half\nthree\n");
    CHECK(file.view().caret() == text::Position{2, 2});
    CHECK_FALSE(file.unsaved());
    CHECK(desk.messages.empty());
}

TEST_CASE("line endings that another program changed are kept when the text is saved") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\ntwo\n");
    TextFile& file = desk.open(path);
    desk.folder.write("a.txt", "one\r\ntwo\r\n");
    desk.look_at_disk();
    CHECK_FALSE(file.unsaved());
    Desk::type(file, "mine ");
    CHECK(desk.save(file));
    CHECK(desk.folder.read("a.txt") == "mine one\r\ntwo\r\n");
}

TEST_CASE("a text with unsaved words stays when the disk changes") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    TextFile& file = desk.open(path);
    Desk::type(file, "mine ");
    desk.folder.write("a.txt", "theirs\n");
    desk.look_at_disk();
    desk.look_at_disk();
    CHECK(file.text().str() == "mine one\n");
    CHECK(desk.messages.size() == 1); // told once
}

TEST_CASE("a deleted file keeps its text and its tab says so") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    TextFile& file = desk.open(path);
    std::filesystem::remove(path);
    desk.look_at_disk();
    CHECK_FALSE(file.gone()); // many programs save by deleting first
    desk.let_time_pass();
    CHECK(file.gone());
    CHECK(file.unsaved());
    CHECK(desk.save(file));
    CHECK(desk.folder.read("a.txt") == "one\n");
    CHECK_FALSE(file.gone());
}

TEST_CASE("saving twice in a row writes the last words") {
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "");
    TextFile& file = desk.open(path);
    Desk::type(file, "first");
    desk.saver.save(file);
    Desk::type(file, " second");
    CHECK(desk.save(file));
    CHECK(desk.folder.read("a.txt") == "first second");
    CHECK_FALSE(file.unsaved());
}

TEST_CASE("saving everything stops at the first question") {
    Desk desk;
    const std::string first = desk.folder.write("a.txt", "a\n");
    const std::string second = desk.folder.write("b.txt", "b\n");
    Desk::type(desk.open(first), "1");
    Desk::type(desk.open(second), "2");
    desk.folder.write("a.txt", "theirs\n");
    int answers = 0;
    desk.saver.save_all(desk.files.texts(), [&answers](bool saved) { answers += saved ? 1 : 100; });
    platform::settle();
    CHECK(answers == 0);
    CHECK(desk.folder.read("b.txt") == "b\n");
    desk.answer("Keep mine");
    CHECK(answers == 1);
    CHECK(desk.folder.read("a.txt") == "1a\n");
    CHECK(desk.folder.read("b.txt") == "2b\n");
}

TEST_CASE("whoever waits for a save shares the answer to its question, and is forgotten without one") {
    Desk desk;
    TextFile& file = desk.open(desk.folder.write("a.txt", "one\n"));
    Desk::type(file, "mine ");
    desk.folder.write("a.txt", "theirs\n");
    int told = 0;
    desk.saver.save(file);
    desk.saver.save(file, [&told](bool saved) { told += saved ? 1 : 100; });
    platform::settle();
    REQUIRE(desk.questions.size() == 1);

    SUBCASE("answered") {
        desk.answer("Keep mine");
        CHECK(told == 1);
    }
    SUBCASE("left with Escape, and saved much later") {
        desk.questions.clear();
        CHECK_FALSE(desk.save(file));
        desk.answer("Keep mine");
        CHECK(desk.folder.read("a.txt") == "mine one\n");
        CHECK(told == 0);
    }
}

TEST_CASE("what another program writes while a big text goes to the disk stays") {
    const guoi::test::TemporaryFolder folder;
    guoi::window::WriteJob job;
    job.path = folder.write("a.txt", "one\n");
    job.text = text::Text(std::string(50'000'000, 'x'));
    job.stamp = platform::stamp(job.path);
    std::jthread other([&](const std::stop_token& stop) {
        const auto alone = [&] { return std::distance(std::filesystem::directory_iterator(folder.path()), {}) == 1; };
        while (alone() && !stop.stop_requested()) std::this_thread::yield();
        folder.write("a.txt", "theirs\n"); // the new text is beside it, and not all of it
    });
    const guoi::window::Written written = write_text(job);
    other.request_stop();
    other.join();
    CHECK(folder.read("a.txt") == "theirs\n");
    CHECK(written.stamp != platform::stamp(job.path));
}

TEST_CASE("closing right after saving waits for the disk and does not ask") {
    Desk desk;
    TextFile& file = desk.open(desk.folder.write("a.txt", "one\n"));
    const std::vector<int> tab{desk.files.tabs().current()->id};
    Desk::type(file, "mine ");
    desk.saver.save(file);
    desk.closing.close(tab);
    CHECK(desk.questions.empty());

    SUBCASE("the text is written, and the tab goes") {
        platform::settle();
        CHECK(desk.questions.empty());
        CHECK(desk.tab_names().empty());
        CHECK(desk.folder.read("a.txt") == "mine one\n");
    }
    SUBCASE("somebody who types on is asked about the new words") {
        Desk::type(file, "and more ");
        platform::settle();
        CHECK(desk.questions.size() == 1);
        CHECK(desk.tab_names().size() == 1);
    }
    SUBCASE("whoever closes again before a slow disk is done is asked") {
        desk.closing.close(tab);
        platform::settle();
        CHECK(desk.questions.size() == 1);
        CHECK(desk.tab_names().size() == 1);
        desk.answer("Do not save");
        CHECK(desk.tab_names().empty());
    }
}

TEST_CASE("a tab does not go when the save before it did not work") {
    if (::geteuid() == 0) return; // root may write everywhere
    Desk desk;
    const std::string path = desk.folder.write("a.txt", "one\n");
    TextFile& file = desk.open(path);
    Desk::type(file, "mine ");
    ::chmod(path.c_str(), 0400);
    desk.saver.save(file);
    desk.closing.close({desk.files.tabs().current()->id});
    platform::settle();
    CHECK(desk.tab_names().size() == 1);
    CHECK(file.text().str() == "mine one\n");
    CHECK(file.unsaved());
}
