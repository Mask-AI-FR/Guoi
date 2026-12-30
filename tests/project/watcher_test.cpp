// Which folders are watched when not all of them can be.
#include "project/watcher.hpp"
#include "support.hpp"

#include <doctest/doctest.h>

using guoi::project::Watcher;
using guoi::test::Project;
using Need = Watcher::Need;

TEST_CASE("folders on the screen stay watched when there is no room for more") {
    const Project project;
    for (const char* name : {"api", "bread", "cart", "docs"}) guoi::test::fs::create_directory(project.path / name);
    Watcher watcher([](const Watcher::News&) {}, 3);
    for (const char* name : {"api", "bread", "cart"}) REQUIRE(watcher.watch(project.full(name), Need::nice));
    CHECK(watcher.sees_all());
    CHECK_FALSE(watcher.watch(project.full("docs"), Need::nice));
    CHECK_FALSE(watcher.sees_all());

    // Somebody opens folders in the tree. Each takes the place of one nobody sees.
    for (const char* name : {"api", "cart", "docs"}) CHECK(watcher.watch(project.full(name), Need::must));
    for (const char* name : {"api", "cart", "docs"}) CHECK(watcher.watches(project.full(name)));
    CHECK_FALSE(watcher.watches(project.full("bread")));
    // Now all of them are seen, so the next one has to do without.
    CHECK_FALSE(watcher.watch(project.full("bread"), Need::must));
}
