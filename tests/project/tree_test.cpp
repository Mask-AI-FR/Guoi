#include "project/file_work.hpp"
#include "project/tree.hpp"
#include "support.hpp"

#include <sys/stat.h>

#include <memory>
#include <string>

using namespace guoi;
using namespace guoi::project;
using guoi::test::Project;
using guoi::test::soon;
namespace fs = std::filesystem;

namespace {

struct Grown {
    Index index;
    Tree tree;

    explicit Grown(const Project& project) : index(project.path.string(), nullptr), tree(index) { settle(); }

    // Folders are read when they are asked for, so it takes a few rounds.
    void settle() {
        do {
            static_cast<void>(tree.rows());
            platform::settle();
        } while (tree.stale());
    }

    // One line per row, moved in: "src/", " main.py", " (empty)".
    std::string text() {
        settle();
        std::string out;
        for (const Tree::Row& row : tree.rows()) {
            out += std::string(static_cast<std::size_t>(row.depth), ' ');
            if (row.entry) out += row.entry->name + (row.entry->folder ? "/" : "");
            else out += row.note == Tree::Row::Note::empty ? "(empty)" : "(trouble)";
            out += '\n';
        }
        return out;
    }
};

} // namespace

TEST_CASE("the tree shows what is inside open folders, and says when there is nothing") {
    const Project project;
    project.write("shop/orders.py");
    project.write("shop/old/notes.txt");
    project.write("readme.md");
    fs::create_directory(project.path / "empty");
    Grown grown(project);
    CHECK(grown.text() == "empty/\nshop/\nreadme.md\n");
    grown.tree.set_open(project.full("shop"), true);
    grown.tree.set_open(project.full("empty"), true);
    CHECK(grown.text() == "empty/\n (empty)\nshop/\n old/\n orders.py\nreadme.md\n");
    grown.tree.open_above(project.full("shop/old/notes.txt"));
    CHECK(grown.tree.place_of(project.full("shop/old/notes.txt")) == std::nullopt);
    grown.settle();
    CHECK(grown.tree.place_of(project.full("shop/old/notes.txt")) == 4);
}

TEST_CASE("open folders stay open: under a new name, and when the project is opened again") {
    const Project project;
    project.write("shop/old/notes.txt");
    {
        Grown grown(project);
        grown.tree.open_above(project.full("shop/old/notes.txt"));
        CHECK(grown.text() == "shop/\n old/\n  notes.txt\n");
        REQUIRE(move_file(project.full("shop"), project.full("store")));
        grown.tree.moved(project.full("shop"), project.full("store"));
        grown.index.touched({project.full("shop"), project.full("store")});
        CHECK(soon([&] { return grown.text() == "store/\n old/\n  notes.txt\n"; }));
    }
    Grown again(project);
    CHECK(again.text() == "store/\n old/\n  notes.txt\n");
}

TEST_CASE("making a file never touches one that is there") {
    const Project project;
    project.write("a.txt", "mine\n");
    CHECK(make_file(project.full("a.txt")).reason() == "This name is already taken");
    CHECK(make_folder(project.full("a.txt")).reason() == "This name is already taken");
    CHECK(project.text("a.txt") == "mine\n");
    CHECK(make_file(project.full("x/y/new.txt")));
    CHECK(project.text("x/y/new.txt").empty());
    CHECK(make_file(project.full("a.txt/under.txt")).reason() == "There is a file where the folder would be");
    CHECK(make_folder(project.full("p/q")));
    CHECK(fs::is_directory(project.path / "p/q"));
}

TEST_CASE("moving a file never replaces another one") {
    const Project project;
    project.write("a.txt", "first\n");
    project.write("b.txt", "second\n");
    project.write("shop/a.txt", "third\n");
    CHECK(move_file(project.full("a.txt"), project.full("b.txt")).reason() == "This name is already taken");
    CHECK(move_file(project.full("a.txt"), project.full("shop/a.txt")).reason() == "This name is already taken");
    CHECK(project.text("a.txt") == "first\n");
    CHECK(project.text("b.txt") == "second\n");
    CHECK(project.text("shop/a.txt") == "third\n");
    CHECK(move_file(project.full("shop"), project.full("shop/inside/shop")).reason() == "A folder cannot go into itself");
    CHECK(move_file(project.full("a.txt"), project.full("A.txt")));
    CHECK(move_file(project.full("A.txt"), project.full("deep/er/a.txt")));
    CHECK(project.text("deep/er/a.txt") == "first\n");
    CHECK(move_file(project.full("nowhere"), project.full("c.txt")).reason() == "It is no longer there");
}

TEST_CASE("a name that can not work is told apart from one that can") {
    CHECK(trouble_with_name("orders.py", false).empty());
    CHECK(trouble_with_name("a/b/c.txt", true).empty());
    CHECK(trouble_with_name("Crème brûlée (2).md", false).empty());
    CHECK_FALSE(trouble_with_name("", true).empty());
    CHECK_FALSE(trouble_with_name("a/b", false).empty());
    CHECK_FALSE(trouble_with_name("/a", true).empty());
    CHECK_FALSE(trouble_with_name("a//b", true).empty());
    CHECK_FALSE(trouble_with_name("a/../b", true).empty());
    CHECK_FALSE(trouble_with_name(".", true).empty());
    CHECK_FALSE(trouble_with_name(std::string(256, 'x'), true).empty());
}
