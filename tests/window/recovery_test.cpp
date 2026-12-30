#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "window/recovery.hpp"
#include "window/temporary_folder.hpp"

#include <doctest/doctest.h>

#include <unistd.h>

#include <filesystem>
#include <functional>
#include <utility>
#include <vector>

using namespace guoi::window;
using guoi::test::TemporaryFolder;
namespace platform = guoi::platform;
namespace text = guoi::text;

namespace {

// Timers that go off when the test says so.
struct Clockwork {
    std::vector<std::pair<float, std::function<void()>>> timers;
    Clockwork() {
        platform::set_window_hooks({[] {}, [] {}, [this](float seconds, std::function<void()> task) { timers.emplace_back(seconds, std::move(task)); }});
    }
    ~Clockwork() { platform::set_window_hooks({}); }
    // Those that were asked for later than that go on waiting.
    void ring(float longest = 1000) {
        for (auto& [seconds, task] : std::exchange(timers, {})) {
            if (seconds <= longest) task();
            else timers.emplace_back(seconds, std::move(task));
        }
        platform::settle();
    }
};

std::size_t notes_in(const TemporaryFolder& folder) {
    std::size_t out = 0;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(folder.path())) out += entry.path().extension() == ".txt";
    return out;
}

Note note(const std::string& path, const std::string& words) {
    Note out;
    out.path = path;
    out.text = text::Text(words);
    out.format.line_ending = text::LineEnding::crlf;
    out.stamp = 18'000'000'000'000'000'000ull;
    return out;
}

} // namespace

TEST_CASE("a note keeps everything about a text") {
    Note before = note("/p/a b.py", "one\n\"two\"\n\ntéxt");
    before.format.encoding = text::Encoding::windows_1252;
    const auto after = note_from_bytes(note_to_bytes(before));
    REQUIRE(after);
    CHECK(after->path == before.path);
    CHECK(after->text.str() == before.text.str());
    CHECK(after->format.encoding == before.format.encoding);
    CHECK(after->format.line_ending == before.format.line_ending);
    CHECK(after->stamp == before.stamp);
    CHECK_FALSE(note_from_bytes("no note at all"));
    CHECK_FALSE(note_from_bytes("{broken\nwords"));
}

TEST_CASE("after a crash the unsaved texts are found, once") {
    const TemporaryFolder folder;
    {
        // A crash: the lock goes with the program, the notes stay.
        const auto window = NoteFolder::make(folder.path() + "/unsaved");
        REQUIRE(window);
        CHECK(window->write(1, note("/p/a.py", "first")));
        CHECK(window->write(2, note("", "second")));
        CHECK(NoteFolder::left_behind(folder.path() + "/unsaved").empty()); // still running
    }
    const auto found = NoteFolder::left_behind(folder.path() + "/unsaved");
    REQUIRE(found.size() == 1);
    CHECK(found[0]->read().size() == 2);
    CHECK(NoteFolder::left_behind(folder.path() + "/unsaved").empty()); // the first one has them
}

TEST_CASE("words that cannot be read stay on the disk, whatever happens to the others") {
    const TemporaryFolder folder;
    const std::string above = folder.path() + "/unsaved";
    {
        const auto window = NoteFolder::make(above);
        REQUIRE(window);
        CHECK(window->write(1, note("/p/a.py", "first")));
        CHECK(window->write(2, note("/p/b.py", "second")));
    }
    const std::filesystem::path place = std::filesystem::directory_iterator(above)->path();
    REQUIRE(platform::write_file(place / "2.txt", "half a note"));

    // A folder that says nothing does not count as empty.
    std::filesystem::permissions(place, std::filesystem::perms::owner_write | std::filesystem::perms::owner_exec);
    (void)NoteFolder::left_behind(above);
    std::filesystem::permissions(place, std::filesystem::perms::owner_all);
    CHECK(std::filesystem::exists(place / "1.txt"));

    const auto found = NoteFolder::left_behind(above);
    REQUIRE(found.size() == 1);
    CHECK(found[0]->read().size() == 1);
    found[0]->remove_read();
    CHECK_FALSE(std::filesystem::exists(place / "1.txt"));
    CHECK(*platform::read_file(place / "2.txt") == "half a note");
}

TEST_CASE("notes are written after typing stops and go when the text is saved") {
    const TemporaryFolder folder;
    Clockwork clock;
    Recovery recovery(folder.path() + "/unsaved", [](const std::string&, bool) { FAIL("writing should work"); });
    recovery.typed(7, note("/p/a.py", "words"));
    CHECK_FALSE(std::filesystem::exists(folder.path() + "/unsaved"));
    for (int i = 0; i < 100 && !clock.timers.empty(); ++i) {
        ::usleep(20'000);
        clock.ring();
    }
    CHECK(notes_in(folder) == 1);
    recovery.forget(7);
    platform::settle();
    CHECK(notes_in(folder) == 0);
}

TEST_CASE("somebody who types without a pause has a copy after two seconds") {
    const TemporaryFolder folder;
    Clockwork clock;
    Recovery recovery(folder.path() + "/unsaved", [](const std::string&, bool) { FAIL("writing should work"); });
    for (int i = 0; i < 22; ++i) {
        recovery.typed(1, note("/p/a.py", "words"));
        ::usleep(100'000);
        clock.ring();
    }
    CHECK(notes_in(folder) == 1);
}

TEST_CASE("the note of a small text does not wait for a big one") {
    const TemporaryFolder folder;
    Clockwork clock;
    Recovery recovery(folder.path() + "/unsaved", [](const std::string&, bool) { FAIL("writing should work"); });
    recovery.typed(1, note("/p/big.txt", std::string(6u << 20, 'x')));
    clock.ring(); // too early for so much text: it looks again in some seconds
    recovery.typed(2, note("/p/a.py", "words"));
    ::usleep(1'000'000);
    clock.ring(1.5f);
    CHECK(notes_in(folder) == 1);
}

TEST_CASE("a window that closes in the usual way leaves nothing behind") {
    const TemporaryFolder folder;
    Clockwork clock;
    {
        Recovery recovery(folder.path() + "/unsaved", {});
        recovery.typed(1, note("/p/a.py", "words"));
        recovery.take_over({}); // writes at once
        platform::settle();
        CHECK_FALSE(std::filesystem::is_empty(folder.path() + "/unsaved"));
    }
    CHECK(std::filesystem::is_empty(folder.path() + "/unsaved"));
}

TEST_CASE("texts brought back are written again before their old notes go") {
    const TemporaryFolder folder;
    Clockwork clock;
    const std::string above = folder.path() + "/unsaved";
    { CHECK(NoteFolder::make(above)->write(1, note("/p/a.py", "words"))); }
    auto old = NoteFolder::left_behind(above);
    REQUIRE(old.size() == 1);
    Recovery recovery(above, {});
    recovery.typed(5, old[0]->read()[0]);
    recovery.take_over(std::move(old));
    platform::settle();
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(above)) {
        if (entry.path().extension() == ".txt") files.push_back(entry.path());
    }
    REQUIRE(files.size() == 1);
    CHECK(files[0].filename() == "5.txt");
}

TEST_CASE("nobody else on the computer can read unsaved texts") {
    const TemporaryFolder folder;
    const auto window = NoteFolder::make(folder.path() + "/unsaved");
    REQUIRE(window);
    using std::filesystem::perms;
    CHECK(std::filesystem::status(folder.path() + "/unsaved").permissions() == perms::owner_all);
}
