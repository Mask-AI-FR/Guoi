#include "git/repositories.hpp"

#include "sandbox.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

std::string names(const Repositories& repositories) {
    std::string out;
    for (const auto& one : repositories.all()) out += one->name() + " ";
    return out;
}

} // namespace

TEST_CASE("a folder that holds many repositories shows each of them") {
    const Sandbox box;
    const std::string desk = (box.path / "desk").string();
    for (const char* name : {"desk/shop", "desk/Bakery", "desk/clients/one", "desk/too/deep/down", "desk/node_modules/lib", "desk/.hidden"}) (void)box.repository(name);
    fs::create_directories(desk + "/notes");
    box.write(desk + "/clients/one/new.txt", "1\n");
    int news = 0;
    Repositories repositories(desk, [&news] { ++news; });
    platform::settle();
    CHECK(news > 0);
    CHECK(names(repositories) == "Bakery one shop ");
    REQUIRE(repositories.current());
    CHECK(repositories.current()->name() == "one"); // the only one with changes
    CHECK(repositories.changed_files() == 1);
    CHECK(repositories.change_of(desk + "/clients/one/new.txt")->what == What::added);
    CHECK_FALSE(repositories.change_of(desk + "/shop/a.txt"));
    CHECK_FALSE(repositories.of(desk + "/notes/a.txt"));
    CHECK(repositories.of(desk + "/shop/deep/a.txt")->name() == "shop");
    repositories.choose(desk + "/shop");
    CHECK(repositories.current()->name() == "shop");
}

TEST_CASE("a folder inside a repository belongs to it") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/src/deep/a.txt", "1\n");
    Repositories repositories(root + "/src", {});
    platform::settle();
    REQUIRE(repositories.current());
    CHECK(repositories.current()->root() == root);
    CHECK(repositories.change_of(root + "/src/deep/a.txt"));
}

TEST_CASE("a repository inside another is found, unless that one ignores it") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    (void)box.repository("shop/part");
    (void)box.repository("shop/cache/downloaded");
    box.write(root + "/.gitignore", "cache/\n");
    Repositories repositories(root, {});
    platform::settle();
    CHECK(names(repositories) == "part shop ");
    CHECK(repositories.current()->name() == "shop");
    CHECK(repositories.of(root + "/part/a.txt")->name() == "part");
    CHECK(repositories.of(root)->name() == "shop");
}

TEST_CASE("a folder without Git can start with one press, and new files are seen after") {
    const Sandbox box;
    const std::string folder = (box.path / "fresh").string();
    box.write(folder + "/a.txt", "1\n");
    Repositories repositories(folder, {});
    platform::settle();
    CHECK(repositories.all().empty());
    CHECK_FALSE(repositories.current());
    Outcome outcome;
    repositories.create([&outcome](Outcome made) { outcome = std::move(made); });
    platform::settle();
    CHECK(outcome.good);
    REQUIRE(repositories.current());
    CHECK(repositories.current()->status().branch == "main");
    CHECK(repositories.changed_files() == 1);
    box.write(folder + "/b.txt", "1\n");
    repositories.refresh({folder + "/b.txt"});
    platform::settle();
    CHECK(repositories.changed_files() == 2);
}

TEST_CASE("a repository that appears later is found, one that is gone leaves") {
    const Sandbox box;
    const std::string desk = (box.path / "desk").string();
    (void)box.repository("desk/one");
    Repositories repositories(desk, {});
    platform::settle();
    (void)box.repository("desk/two");
    repositories.refresh({desk + "/two"});
    platform::settle();
    CHECK(names(repositories) == "one two ");
    fs::remove_all(desk + "/one");
    repositories.refresh();
    platform::settle();
    CHECK(names(repositories) == "two ");
}

TEST_CASE("commands run one after the other, and each answer comes with the new status") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/a.txt", "1\n");
    box.write(root + "/b.txt", "1\n");
    Repository repository(root, {});
    std::vector<std::size_t> left;
    std::vector<bool> good;
    const auto note = [&](const Outcome& outcome) {
        good.push_back(outcome.good);
        left.push_back(repository.status().files.size());
    };
    repository.commit("One", {root + "/a.txt"}, note);
    CHECK(repository.working());
    repository.commit("Two", {root + "/b.txt"}, note);
    repository.push(note);
    platform::settle();
    CHECK_FALSE(repository.working());
    CHECK(good == std::vector<bool>{true, true, false});
    CHECK(left == std::vector<std::size_t>{1, 0, 0});
    CHECK(box.git(root, {"log", "--format=%s"}) == "Two\nOne\n");
}

TEST_CASE("many calls to refresh in a row ask Git only a few times and see the last state") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    int news = 0;
    Repository repository(root, [&news] { ++news; });
    for (int i = 0; i < 100; ++i) {
        box.write(root + "/file" + std::to_string(i), "1\n");
        repository.refresh();
    }
    platform::settle();
    CHECK(repository.status().files.size() == 100);
    CHECK(news <= 3);
}

TEST_CASE("both versions of a file are read, with what is special about them") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/old.txt", "one\ntwo\nthree\nfour\n");
    box.write(root + "/ends.txt", "a\nb\n");
    box.write(root + "/run.sh", "echo\n");
    box.write(root + "/gone.txt", "bye\n");
    box.write(root + "/picture.png", std::string("\x89PNG\0\0\1", 7));
    box.commit_all(root);
    box.git(root, {"mv", "old.txt", "new.txt"});
    box.write(root + "/ends.txt", "a\r\nb\r\n");
    fs::permissions(root + "/run.sh", fs::perms::owner_all);
    fs::remove(root + "/gone.txt");
    box.write(root + "/picture.png", std::string("\x89PNG\0\0\2", 7));
    box.write(root + "/fresh.txt", "hello\n");
    Repository repository(root, {});
    repository.refresh();
    platform::settle();
    const auto read = [&](const std::string& name) {
        Versions out;
        repository.versions(root + "/" + name, [&out](Versions versions) { out = std::move(versions); });
        platform::settle();
        return out;
    };
    CHECK(read("new.txt").before.str() == "one\ntwo\nthree\nfour\n");
    CHECK(read("ends.txt").only.find("ends of the lines") != std::string::npos);
    CHECK(read("run.sh").only.find("run as a program") != std::string::npos);
    CHECK_FALSE(read("gone.txt").is_there);
    CHECK(read("gone.txt").before.str() == "bye\n");
    CHECK(read("picture.png").binary);
    CHECK_FALSE(read("fresh.txt").was_there);
    CHECK(read("fresh.txt").now.str() == "hello\n");

    fs::permissions(root + "/ends.txt", fs::perms::none);
    CHECK_FALSE(read("ends.txt").problem.empty()); // and nobody is told that it is too big
    CHECK_FALSE(read("ends.txt").too_big);
    fs::remove(root + "/run.sh");
    box.write(root + "/run.sh/part.txt", "a folder with the name of the file\n");
    CHECK_FALSE(read("run.sh").is_there);
    CHECK(read("run.sh").before.str() == "echo\n");
}
