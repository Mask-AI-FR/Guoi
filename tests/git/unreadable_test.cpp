// Projects that Git cannot read, now or any more: nobody may claim that nothing
// changed there. The bar at the bottom of the window believes `Status::known`.
#include "bakery.hpp"
#include "open_folder.hpp"

#include <filesystem>

using namespace guoi;
using namespace guoi::git;

namespace {

constexpr const char* kReason = "The settings of Git cannot be read.";

const Status& status_of(const OpenFolder& open) { return open.repositories.current()->status(); }

bool enabled(OpenFolder& open, std::string_view id) {
    for (const keys::Command& command : open.changes.commands()) {
        if (command.id == id) return command.enabled();
    }
    return false;
}

} // namespace

TEST_CASE("a saved project that Git can read no more says why, until it can again") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::commit_all(root);
    OpenFolder open(root);
    if (!open.stage.works()) return;
    REQUIRE(open.stage.shows("Everything is saved in Git"));
    CHECK(status_of(open).known);

    const std::string settings = Sandbox::read(root + "/.git/config");
    Sandbox::write(root + "/.git/config", "[core\n");
    open.look_again();
    CHECK_FALSE(status_of(open).known);
    CHECK_MESSAGE(open.stage.shows(kReason), open.stage.words());
    CHECK_FALSE(open.stage.shows("Everything is saved in Git"));
    CHECK_FALSE(enabled(open, "changes.branch"));

    Sandbox::write(root + "/.git/config", settings);
    REQUIRE(open.stage.click("Try again"));
    open.look_again();
    CHECK(status_of(open).known);
    CHECK(status_of(open).problem.empty());
    CHECK_MESSAGE(open.stage.shows("Everything is saved in Git"), open.stage.words());
    CHECK(enabled(open, "changes.branch"));
}

TEST_CASE("changes that were seen stay in sight when Git can read the project no more") {
    const Sandbox box;
    const std::string root = make_bakery(box);
    OpenFolder open(root);
    if (!open.stage.works()) return;
    REQUIRE(open.stage.shows("orders.py"));
    Sandbox::write(root + "/.git/config", "[core\n");
    open.look_again();
    CHECK_FALSE(status_of(open).problem.empty());
    CHECK(status_of(open).known); // there is a list to show
    CHECK_MESSAGE(open.stage.shows("orders.py"), open.stage.words());
}

TEST_CASE("one project that Git cannot read does not make the view jump away from another") {
    const Sandbox box;
    const std::string broken = box.repository("street/anchovy"); // the first by name
    Sandbox::write(broken + "/.git/config", "[core\n");
    const std::string bread = box.repository("street/bread");
    Sandbox::write(bread + "/oven.txt", "hot\n");
    OpenFolder open((box.path / "street").string());
    open.rest();
    REQUIRE(open.repositories.all().size() == 2);
    CHECK(open.repositories.current()->name() == "bread"); // the one with changes
    std::filesystem::remove(bread + "/oven.txt");
    open.look_again();
    CHECK(status_of(open).files.empty());
    CHECK(open.repositories.current()->name() == "bread");
}
