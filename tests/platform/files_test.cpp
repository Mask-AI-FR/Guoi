#include "platform/files.hpp"
#include "platform/unfinished.hpp"

#include <doctest/doctest.h>

#include <sched.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

using namespace guoi::platform;

namespace {

struct Folder {
    fs::path path;
    Folder() {
        std::string name = (fs::temp_directory_path() / "guoi-test-XXXXXX").string();
        path = ::mkdtemp(name.data());
    }
    ~Folder() { fs::remove_all(path); }
};

// What `work` says in a child process that sees an empty disk of its own at
// `where`; nobody else sees it. Nothing when this computer does not allow it.
// `settings` are those of a tmpfs, such as "size=64k".
template <typename Work>
std::optional<bool> with_another_disk(const fs::path& where, Work work, const char* settings = nullptr) {
    constexpr int kNotAllowed = 2;
    const uid_t user = ::getuid();
    const gid_t group = ::getgid();
    const pid_t child = ::fork();
    if (child == 0) {
        if (::unshare(CLONE_NEWUSER | CLONE_NEWNS) != 0) ::_exit(kNotAllowed);
        std::ofstream("/proc/self/setgroups") << "deny";
        std::ofstream("/proc/self/uid_map") << user << ' ' << user << " 1";
        std::ofstream("/proc/self/gid_map") << group << ' ' << group << " 1";
        if (::mount("none", where.c_str(), "tmpfs", 0, settings) != 0) ::_exit(kNotAllowed);
        ::_exit(work() ? 0 : 1);
    }
    int ended = 0;
    if (child < 0 || ::waitpid(child, &ended, 0) != child) return std::nullopt;
    if (WIFEXITED(ended) && WEXITSTATUS(ended) == kNotAllowed) return std::nullopt;
    return WIFEXITED(ended) && WEXITSTATUS(ended) == 0;
}

// A group this person may give to a file, other than the one new files get.
std::optional<gid_t> second_group() {
    std::vector<gid_t> groups(static_cast<std::size_t>(std::max(::getgroups(0, nullptr), 0)));
    if (::getgroups(static_cast<int>(groups.size()), groups.data()) < 0) return std::nullopt;
    const auto other = std::ranges::find_if(groups, [](gid_t group) { return group != ::getegid(); });
    return other == groups.end() ? std::nullopt : std::optional(*other);
}

gid_t group_of(const fs::path& path) {
    struct stat info {};
    REQUIRE(::stat(path.c_str(), &info) == 0);
    return info.st_gid;
}

} // namespace

TEST_CASE("a file is written, read and replaced") {
    const Folder folder;
    const fs::path file = folder.path / "new/one.txt";
    REQUIRE(write_file(file, "first"));
    CHECK(*read_file(file) == "first");
    const auto before = stamp(file);
    REQUIRE(write_file(file, "second one"));
    CHECK(*read_file(file) == "second one");
    CHECK(stamp(file) != before);
    CHECK(std::distance(fs::directory_iterator(file.parent_path()), fs::directory_iterator()) == 1);
}

TEST_CASE("a file that is being written when the app ends is whole") {
    const Folder folder;
    const fs::path file = folder.path / "long.txt";
    REQUIRE(write_file(file, "old"));
    const std::string words(32 * 1024 * 1024, 'a');
    std::atomic<bool> ended = false;
    std::thread writer([&] {
        (void)write_file(file, words);
        ended = true;
    });
    // The new text begins its life beside the old one.
    while (!ended && std::distance(fs::directory_iterator(folder.path), fs::directory_iterator()) == 1) std::this_thread::yield();
    wait_for_the_unfinished();
    CHECK(fs::file_size(file) == words.size());
    writer.join();
}

TEST_CASE("permissions, links and second names survive a save") {
    const Folder folder;
    const fs::path file = folder.path / "run.sh";
    REQUIRE(write_file(file, "a"));
    fs::permissions(file, fs::perms::owner_all);
    fs::create_symlink(file, folder.path / "link");
    REQUIRE(write_file(folder.path / "link", "b"));
    CHECK(fs::is_symlink(folder.path / "link"));
    CHECK(*read_file(file) == "b");
    CHECK((fs::status(file).permissions() & fs::perms::owner_exec) != fs::perms::none);
    fs::create_hard_link(file, folder.path / "twin");
    REQUIRE(write_file(file, "c"));
    CHECK(*read_file(folder.path / "twin") == "c");
    CHECK(std::distance(fs::directory_iterator(folder.path), fs::directory_iterator()) == 3); // nothing else is left there
}

TEST_CASE("the group of a file, and what others put on it, survive a save") {
    const Folder folder;
    const fs::path file = folder.path / "shared.txt", noted = folder.path / "noted.txt";
    REQUIRE(write_file(file, "first"));
    REQUIRE(write_file(noted, "first"));
    if (const auto group = second_group()) {
        REQUIRE(::chown(file.c_str(), static_cast<uid_t>(-1), *group) == 0);
        REQUIRE(write_file(file, "second"));
        CHECK(group_of(file) == *group);
        // Where the group cannot be given to a new file, the old file stays.
        fs::create_directory(folder.path / "disk");
        const auto saved = with_another_disk(folder.path / "disk", [&] { return static_cast<bool>(write_file(file, "third")); });
        if (saved) CHECK(*saved);
        CHECK(group_of(file) == *group);
        CHECK(*read_file(file) == (saved ? "third" : "second"));
    } else {
        MESSAGE("not tested: this person is in one group only");
    }
    if (::setxattr(noted.c_str(), "user.note", "mine", 4, 0) != 0) {
        MESSAGE("not tested: this disk keeps no notes on files");
        return;
    }
    REQUIRE(write_file(noted, "second"));
    CHECK(::getxattr(noted.c_str(), "user.note", nullptr, 0) == 4);
    CHECK(*read_file(noted) == "second");
    CHECK(std::distance(fs::directory_iterator(folder.path), {}) <= 3); // nothing is left beside them
}

TEST_CASE("a save lets nobody in who was kept out before") {
    const Folder folder;
    const fs::path file = folder.path / "orders.txt";
    REQUIRE(write_file(file, "a"));
    // One more person may read and write it, and its group may do nothing:
    // the owner, a person, the group, the most that is given, the others.
    struct Rule {
        std::uint16_t who, may;
        std::uint32_t id;
    };
    const std::uint32_t nobody = 0xFFFFFFFF;
    const std::array<Rule, 5> rules{{{1, 6, nobody}, {2, 6, ::getuid() + 1}, {4, 0, nobody}, {16, 6, nobody}, {32, 0, nobody}}};
    std::string list("\2\0\0\0", 4);
    list.append(reinterpret_cast<const char*>(rules.data()), sizeof rules);
    constexpr const char* kRules = "system.posix_acl_access";
    if (::setxattr(file.c_str(), kRules, list.data(), list.size(), 0) != 0) {
        MESSAGE("not tested: this disk keeps no rules for single people");
        return;
    }
    REQUIRE(write_file(file, "b"));
    CHECK(*read_file(file) == "b");
    CHECK(::getxattr(file.c_str(), kRules, nullptr, 0) == static_cast<ssize_t>(list.size()));
    // A folder can give such rules to every new file. This one never had them.
    REQUIRE(::removexattr(file.c_str(), kRules) == 0);
    REQUIRE(::setxattr(folder.path.c_str(), "system.posix_acl_default", list.data(), list.size(), 0) == 0);
    REQUIRE(write_file(file, "c"));
    CHECK(*read_file(file) == "c");
    CHECK(::getxattr(file.c_str(), kRules, nullptr, 0) < 0);
    CHECK(std::distance(fs::directory_iterator(folder.path), fs::directory_iterator()) == 1);
}

TEST_CASE("only the file somebody knows is replaced, and what comes after it has another stamp") {
    const Folder folder;
    const fs::path file = folder.path / "orders.txt";
    const auto first = replace_file(file, "first", 0);
    REQUIRE(first);
    CHECK(*first == stamp(file));
    std::ofstream(file) << "somebody else";
    CHECK(*first != stamp(file));
    const auto late = replace_file(file, "second", *first);
    REQUIRE(late);
    CHECK(*late == 0);
    CHECK(*replace_file(file, "second", 0) == 0); // for whom there was none
    CHECK(*read_file(file) == "somebody else");
    CHECK(std::distance(fs::directory_iterator(folder.path), fs::directory_iterator()) == 1);

    fs::create_hard_link(file, folder.path / "same.txt");
    const auto over = replace_file(file, "third", stamp(file));
    REQUIRE(over);
    CHECK(*over == stamp(file));
    CHECK(*read_file(folder.path / "same.txt") == "third");
    const auto any = replace_file(file, "fourth", {}); // whatever is there
    REQUIRE(any);
    CHECK(*any == stamp(file));

    fs::permissions(folder.path, fs::perms::owner_read | fs::perms::owner_exec); // nothing may be put beside it
    const auto wrong = replace_file(file, "fifth", *over);
    fs::permissions(folder.path, fs::perms::owner_all);
    REQUIRE(wrong);
    CHECK(*wrong == 0);
    CHECK(*read_file(file) == "fourth");
    fs::remove(file);
    CHECK(*replace_file(file, "fifth", *over) == 0); // deleted, and so it stays
    CHECK_FALSE(fs::exists(file));
    const auto deep = replace_file(folder.path / "shop/orders.txt", "first", 0);
    REQUIRE(deep);
    fs::remove_all(folder.path / "shop");
    CHECK(*replace_file(folder.path / "shop/orders.txt", "second", *deep) == 0);
    CHECK_FALSE(fs::exists(folder.path / "shop")); // its folder too
}

TEST_CASE("what the app keeps for itself is only for the user") {
    const Folder folder;
    const fs::path file = folder.path / "state/sessions/bakery.json";
    const auto rights = [](const fs::path& path) { return static_cast<unsigned>(fs::status(path).permissions()); };
    REQUIRE(write_private_file(file, "{}"));
    CHECK(*read_file(file) == "{}");
    CHECK(rights(file) == 0600);
    CHECK(rights(folder.path / "state/sessions") == 0700);
    CHECK(rights(folder.path / "state") == 0700);
    // Who shares the file on purpose keeps it like that.
    fs::permissions(file, fs::perms(0644));
    REQUIRE(write_private_file(file, "[]"));
    CHECK(*read_file(file) == "[]");
    CHECK(rights(file) == 0644);
}

TEST_CASE("a full disk takes nothing away, not even from a file with two names") {
    const Folder disk;
    const auto unhurt = with_another_disk(disk.path, [&] {
        const fs::path file = disk.path / "orders.txt", other = disk.path / "same.txt";
        const std::string before(40'000, 'a');
        if (!write_file(file, before)) return false;
        fs::create_hard_link(file, other);
        const auto saved = write_file(file, std::string(100'000, 'b'));
        const auto files = std::distance(fs::directory_iterator(disk.path), fs::directory_iterator());
        return !saved && saved.reason() == "The disk is full" && *read_file(file) == before && *read_file(other) == before && files == 2;
    }, "size=64k");
    // Here there is room for the new text once, but not twice.
    const auto kept = with_another_disk(disk.path, [&] {
        const fs::path file = disk.path / "orders.txt";
        if (!write_file(file, "before")) return false;
        fs::create_hard_link(file, disk.path / "same.txt");
        const std::string after(36'000, 'b'), says = "The disk is full. The whole text is in ";
        const std::string reason = write_file(file, after).reason();
        return *read_file(file) == "before" && reason.starts_with(says) && *read_file(disk.path / reason.substr(says.size())) == after;
    }, "size=64k");
    if (!unhurt || !kept) {
        MESSAGE("This computer allows no disk of one's own, so this was not tested");
        return;
    }
    CHECK(*unhurt);
    CHECK(*kept);
}

TEST_CASE("the start of a file is read without the rest") {
    const Folder folder;
    const fs::path file = folder.path / "big.txt";
    REQUIRE(write_file(file, "first line\nsecond line\n"));
    CHECK(*read_start(file, 5) == "first");
    CHECK(*read_start(file, 1000) == "first line\nsecond line\n");
    CHECK_FALSE(read_start(folder.path / "missing", 5));
    CHECK_FALSE(read_start(folder.path, 5)); // a folder
}

TEST_CASE("reading says why it failed") {
    const Folder folder;
    CHECK_FALSE(read_file(folder.path / "missing").reason().empty());
    CHECK(read_file(folder.path).reason() == "This is a folder");
    REQUIRE(write_file(folder.path / "big", "12345"));
    CHECK_FALSE(read_file(folder.path / "big", 4));
    ::mkfifo((folder.path / "pipe").c_str(), 0600);
    CHECK_FALSE(read_file(folder.path / "pipe"));
}

TEST_CASE("a folder says what lies in it, and nothing when it cannot be read") {
    const Folder folder;
    REQUIRE(write_file(folder.path / "notes.txt", ""));
    REQUIRE(write_file(folder.path / "shop" / "orders.py", ""));
    std::set<std::string> names;
    for (const fs::directory_entry& entry : entries_in(folder.path)) names.insert(entry.path().filename().string());
    CHECK(names == std::set<std::string>{"notes.txt", "shop"});
    CHECK(entries_in(folder.path / "notes.txt").empty());
    CHECK(entries_in(folder.path / "gone").empty());
}

TEST_CASE("a file that is out of reach says so in plain words") {
    if (::geteuid() == 0) return; // root may do everything
    const Folder folder;
    const fs::path file = folder.path / "prices.txt";
    REQUIRE(write_file(file, "bread 2"));
    fs::permissions(file, fs::perms::owner_read);
    CHECK(write_file(file, "bread 3").reason() == "You are not allowed to change this file");
    CHECK(*read_file(file) == "bread 2");
    fs::permissions(file, fs::perms::none);
    CHECK(read_file(file).reason() == "You are not allowed to read this file");
    fs::permissions(folder.path, fs::perms::owner_read | fs::perms::owner_exec);
    CHECK(write_file(folder.path / "new.txt", "cake 4").reason() == "You are not allowed to change this folder");
    fs::permissions(folder.path, fs::perms::owner_all);
    CHECK(read_file(folder.path / "gone.txt").reason() == "It is no longer there");
}

TEST_CASE("the trash keeps the file and where it was") {
    const Folder folder;
    ::setenv("XDG_DATA_HOME", (folder.path / "data").c_str(), 1);
    REQUIRE(write_file(folder.path / "a b.txt", "x"));
    REQUIRE(move_to_trash(folder.path / "a b.txt"));
    REQUIRE(write_file(folder.path / "a b.txt", "y"));
    REQUIRE(move_to_trash(folder.path / "a b.txt"));
    CHECK_FALSE(fs::exists(folder.path / "a b.txt"));
    CHECK(*read_file(folder.path / "data/Trash/files/a b.txt") == "x");
    CHECK(*read_file(folder.path / "data/Trash/files/a b.2.txt") == "y");
    CHECK(read_file(folder.path / "data/Trash/info/a b.txt.trashinfo")->find("a%20b.txt") != std::string::npos);
    ::unsetenv("XDG_DATA_HOME");
}

TEST_CASE("a file on another disk goes to the trash of that disk") {
    const Folder folder;
    ::setenv("XDG_DATA_HOME", (folder.path / "data").c_str(), 1);
    const fs::path disk = folder.path / "disk";
    fs::create_directories(disk);
    const fs::path trash = disk / (".Trash-" + std::to_string(::getuid()));
    const auto moved = with_another_disk(disk, [&] {
        const fs::path file = disk / "notes/a b.txt";
        if (!write_file(file, "x") || !move_to_trash(file) || fs::exists(file)) return false;
        const auto note = read_file(trash / "info/a b.txt.trashinfo");
        return *read_file(trash / "files/a b.txt") == "x" && note && note->find("\nPath=notes/a%20b.txt\n") != std::string::npos;
    });
    // Somebody else's link in its place would take the files away.
    const auto refused = with_another_disk(disk, [&] {
        fs::create_directory_symlink(folder.path, trash);
        const fs::path file = disk / "notes.txt";
        return write_file(file, "x") && !move_to_trash(file) && fs::exists(file);
    });
    ::unsetenv("XDG_DATA_HOME");
    if (!moved || !refused) {
        MESSAGE("This computer allows no disk of one's own, so this was not tested");
        return;
    }
    CHECK(*moved);
    CHECK(*refused);
    CHECK(fs::is_empty(folder.path / "data/Trash/info")); // nothing is left behind at home
}

TEST_CASE("a file with the longest name there is can be saved, and goes to the trash") {
    const Folder folder;
    ::setenv("XDG_DATA_HOME", (folder.path / "data").c_str(), 1);
    std::string name = "x";
    while (name.size() < 251) name += "\u00E9";
    name += ".txt";
    REQUIRE(name.size() == 255);
    const fs::path file = folder.path / name;
    for (const std::string words : {"first", "second"}) {
        std::ofstream(file) << "before";
        const auto saved = write_file(file, words);
        CHECK_MESSAGE(saved, saved.reason());
        const auto moved = move_to_trash(file);
        CHECK_MESSAGE(moved, moved.reason());
        CHECK_FALSE(fs::exists(file));
    }
    std::set<std::string> kept;
    for (const auto& entry : fs::directory_iterator(folder.path / "data/Trash/files")) {
        kept.insert(*read_file(entry.path()));
        CHECK(entry.path().stem().string().ends_with("\u00E9")); // cut between two letters
    }
    CHECK(kept == std::set<std::string>{"first", "second"});
    ::unsetenv("XDG_DATA_HOME");
}

TEST_CASE("a copy in the trash leaves the file where it is") {
    const Folder folder;
    ::setenv("XDG_DATA_HOME", (folder.path / "data").c_str(), 1);
    REQUIRE(write_file(folder.path / "notes.txt", "first"));
    REQUIRE(copy_to_trash(folder.path / "notes.txt"));
    REQUIRE(write_file(folder.path / "notes.txt", "second"));
    REQUIRE(copy_to_trash(folder.path / "notes.txt"));
    CHECK(*read_file(folder.path / "notes.txt") == "second");
    CHECK(*read_file(folder.path / "data/Trash/files/notes.txt") == "first");
    CHECK(*read_file(folder.path / "data/Trash/files/notes.2.txt") == "second");
    CHECK(fs::exists(folder.path / "data/Trash/info/notes.2.txt.trashinfo"));
    CHECK_FALSE(copy_to_trash(folder.path / "gone.txt"));
    ::unsetenv("XDG_DATA_HOME");
}

TEST_CASE("files with one name that go to the trash at the same time are all kept") {
    const Folder folder;
    ::setenv("XDG_DATA_HOME", (folder.path / "data").c_str(), 1);
    std::vector<std::thread> threads;
    for (int i = 0; i < 8; ++i) {
        const fs::path file = folder.path / std::to_string(i) / "same.txt";
        REQUIRE(write_file(file, std::to_string(i)));
        threads.emplace_back([file] { (void)move_to_trash(file); });
    }
    for (std::thread& thread : threads) thread.join();
    std::set<std::string> kept;
    for (const auto& entry : fs::directory_iterator(folder.path / "data/Trash/files")) kept.insert(*read_file(entry.path()));
    CHECK(kept.size() == 8);
    ::unsetenv("XDG_DATA_HOME");
}
