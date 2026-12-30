// Pictures of the views, for looking at them:
//   GUOI_PICTURES=/some/folder guoi_git_tests -tc="picture*"
#include "bakery.hpp"
#include "git/branch_menu.hpp"
#include "git/diff_view.hpp"
#include "look/tokens.hpp"
#include "open_folder.hpp"

#include <functional>

using namespace guoi;
using namespace guoi::git;

namespace {

const char* folder() { return std::getenv("GUOI_PICTURES"); }

void save(test::Stage& stage, const std::string& name) {
    for (const auto& [shade, word] : {std::pair{look::Shade::light, "light"}, std::pair{look::Shade::dark, "dark"}}) {
        look::choose(shade, look::Accent::green);
        stage.draw();
        CHECK(stage.save(std::string(folder()) + "/" + name + "-" + word + ".png"));
    }
}

// The side bar at its usual width.
struct SideBar : OpenFolder {
    explicit SideBar(const std::string& root, int width = 240, int height = 440) : OpenFolder(root, width, height) {}
    void save(const std::string& name) { ::save(stage, name); }
};

void add_server(const Sandbox& box, const std::string& root) {
    Sandbox::git(box.path, {"init", "--quiet", "--bare", "server.git"});
    Sandbox::git(root, {"remote", "add", "origin", "https://github.com/ada/bakery.git"});
    // The address people see is GitHub's, the one Git talks to is the folder.
    Sandbox::git(root, {"config", "url." + (box.path / "server.git").string() + ".insteadOf", "https://github.com/ada/bakery.git"});
    Sandbox::git(root, {"push", "--quiet", "--set-upstream", "origin", "main"});
}

// Two branches that both changed the price of bread.
std::string make_conflict(const Sandbox& box) {
    const std::string root = box.repository("bakery");
    for (const char* name : {"shop/orders.py", "shop/prices.py", "shop/window.css"}) Sandbox::write(root + "/" + name, "bread = 1\n");
    Sandbox::commit_all(root);
    Sandbox::git(root, {"switch", "--quiet", "--create", "cake"});
    for (const char* name : {"shop/orders.py", "shop/prices.py", "shop/window.css"}) Sandbox::write(root + "/" + name, "bread = 2\n");
    Sandbox::commit_all(root, "Raise the prices");
    Sandbox::git(root, {"switch", "--quiet", "main"});
    Sandbox::write(root + "/shop/prices.py", "bread = 3\n");
    Sandbox::commit_all(root, "Lower the prices");
    return root;
}

void write_many(const std::string& root) {
    for (int i = 0; i < 40; ++i) Sandbox::write(root + "/shop/recipes/cakes/cake_with_a_rather_long_name_" + std::to_string(i) + ".md", "Flour\n");
    Sandbox::write(root + "/index.html", "<p>Bread</p>\n");
    Sandbox::write(root + "/shop/oven/temperature_controller_settings.json", "{}\n");
}

struct Difference {
    std::shared_ptr<Repository> repository;
    std::unique_ptr<DiffView> view;
    test::Stage stage;
    Difference(const std::string& root, const std::string& file, int width = 930, int height = 400) : stage([this](bamboo::Ui& ui) { return view ? view->build(ui) : bamboo::div(); }, width, height) {
        repository = std::make_shared<Repository>(root, [] { platform::repaint(); });
        repository->refresh();
        platform::settle();
        view = std::make_unique<DiffView>(repository, root + "/" + file, [](const std::string&, int) {});
        rest();
    }
    void rest() {
        for (int i = 0; i < 2; ++i) {
            platform::settle();
            stage.draw();
        }
    }
};

} // namespace

TEST_CASE("picture: the changes of the drawing" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_bakery(box);
    SideBar bar(root);
    bar.stage.click("prices.py");
    bar.save("changes-empty");
    bar.write_message("Round prices to the nearest cent");
    bar.save("changes-typed");
    bar.click_tick("orders.py");
    bar.stage.press(keys::kTab);
    bar.stage.press(keys::kTab);
    bar.save("changes-keyboard");
}

TEST_CASE("picture: many files with long names" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_bakery(box);
    write_many(root);
    std::filesystem::remove(root + "/README.md");
    SideBar bar(root);
    bar.save("changes-many");
}

TEST_CASE("picture: a merge with conflicts" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_conflict(box);
    static_cast<void>(Sandbox::attempt(root, {"merge", "cake"}));
    SideBar bar(root);
    bar.save("changes-merge");
}

TEST_CASE("picture: a rebase that stopped" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_conflict(box);
    static_cast<void>(Sandbox::attempt(root, {"rebase", "cake"}));
    Sandbox::write(root + "/shop/note.txt", "only for me\n");
    SideBar bar(root);
    bar.save("changes-rebase");
}

TEST_CASE("picture: a picked commit that stopped" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_conflict(box);
    static_cast<void>(Sandbox::attempt(root, {"cherry-pick", "cake"}));
    SideBar bar(root);
    bar.save("changes-picked");
}

TEST_CASE("picture: nothing to commit, but something to push or to get" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_bakery(box);
    add_server(box, root);
    SideBar bar(root);
    bar.write_message("Round the prices");
    bar.stage.click("Commit 2 files");
    bar.rest();
    bar.save("clean-saved");
    Sandbox::write(root + "/README.md", "# The bakery\n");
    bar.look_again();
    bar.save("changes-and-push");
    Sandbox::commit_all(root, "Name it");
    bar.look_again();
    bar.stage.click("Push 2 commits");
    bar.rest();
    bar.save("clean-pushed");
}

TEST_CASE("picture: words that are typed and not saved" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_bakery(box);
    SideBar wide(root, 700);
    wide.typed[root + "/shop/prices.py"] = "BREAD = 2\n";
    wide.write_message("Round the prices");
    wide.stage.press(keys::kEnter, keys::kCtrl);
    wide.save("question-unsaved");
    look::close_overlays();
    Sandbox::commit_all(root);
    SideBar bar(root);
    bar.typed[root + "/shop/prices.py"] = "BREAD = 2\n";
    bar.save("clean-unsaved");
}

TEST_CASE("picture: a commit that was refused" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::write(root + "/.git/hooks/pre-commit", "#!/bin/sh\necho 'shop/prices.py:12:5: line too long (84 > 79 characters)' >&2\nexit 1\n");
    std::filesystem::permissions(root + "/.git/hooks/pre-commit", std::filesystem::perms::owner_all);
    SideBar bar(root, 700);
    bar.write_message("Round the prices");
    bar.stage.click("Commit 2 files");
    bar.rest();
    bar.save("question-programs");
    bar.stage.click("Commit");
    bar.rest();
    bar.save("changes-refused");
}

TEST_CASE("picture: Git does not know a name yet" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::git(root, {"config", "--unset", "user.name"});
    Sandbox::git(root, {"config", "--unset", "user.email"});
    SideBar bar(root);
    bar.write_message("Round the prices");
    bar.stage.click("Commit 2 files");
    bar.rest();
    bar.save("changes-author");
}

TEST_CASE("picture: looking at an older commit" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::git(root, {"switch", "--quiet", "--detach"});
    SideBar bar(root);
    bar.save("changes-no-branch");
}

TEST_CASE("picture: several projects in one folder" * doctest::skip(!folder())) {
    const Sandbox box;
    for (const char* name : {"bakery", "butcher", "cheese-and-wine", "fish", "flowers", "greengrocer"}) {
        const std::string root = box.repository(std::string("street/") + name);
        Sandbox::write(root + "/README.md", "# Shop\n");
        Sandbox::commit_all(root);
        if (std::string_view(name).starts_with("b")) Sandbox::write(root + "/README.md", "# My shop\n");
    }
    SideBar bar((box.path / "street").string(), 520, 440);
    bar.rest();
    bar.stage.click("bakery");
    bar.save("changes-projects");
}

TEST_CASE("picture: a folder without Git" * doctest::skip(!folder())) {
    const Sandbox box;
    Sandbox::write(box.path / "plain/letter.txt", "Hello\n");
    SideBar bar((box.path / "plain").string());
    bar.save("no-git");
}

TEST_CASE("picture: the menu of the branch" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_bakery(box);
    add_server(box, root);
    for (int i = 0; i < 14; ++i) Sandbox::git(root, {"branch", "idea-" + std::to_string(i)});
    Sandbox::commit_all(root);
    const auto repository = std::make_shared<Repository>(root, nullptr);
    repository->refresh();
    platform::settle();
    look::close_overlays();
    test::Stage stage([](bamboo::Ui& ui) { return bamboo::div().size_full().bg(look::tokens().slab).child(look::overlays(ui)); }, 520, 440);
    open_branch_menu(repository, 20, 430);
    platform::settle();
    save(stage, "branch-menu");
    look::close_overlays();
}

TEST_CASE("picture: the difference of the drawing" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Difference shown(root, "shop/prices.py");
    save(shown.stage, "diff");
}

TEST_CASE("picture: side by side" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_bakery(box);
    std::string text = Sandbox::read(root + "/shop/prices.py");
    text += "\n\ndef label(name, price):\n    # what stands on the small card in the window, with the price at the end and dots in between so that it can be read from the street\n    return name\n";
    Sandbox::write(root + "/shop/prices.py", text);
    Difference shown(root, "shop/prices.py", 1360, 460);
    save(shown.stage, "diff-side");
}

TEST_CASE("picture: a long difference" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = box.repository("long");
    std::string text;
    for (int i = 1; i <= 1200; ++i) text += "    step_" + std::to_string(i) + "(oven, temperature=" + std::to_string(150 + i % 90) + ")\n";
    Sandbox::write(root + "/bake.py", text);
    Sandbox::commit_all(root);
    for (const int line : {40, 41, 42, 300, 900}) {
        const std::string old = "    step_" + std::to_string(line) + "(oven, temperature=" + std::to_string(150 + line % 90) + ")\n";
        text.replace(text.find(old), old.size(), "    step_" + std::to_string(line) + "(big_oven, temperature=" + std::to_string(200 + line % 90) + ")\n");
    }
    Sandbox::write(root + "/bake.py", text);
    Difference shown(root, "bake.py", 930, 520);
    shown.view->focus();
    shown.stage.draw();
    shown.stage.press(keys::kF1 + 6);
    save(shown.stage, "diff-long");
}

TEST_CASE("picture: a picture that changed" * doctest::skip(!folder())) {
    const Sandbox box;
    const std::string root = make_bakery(box);
    Sandbox::write(root + "/logo.png", std::string("\x89PNG\r\n\x1a\n\0\0\0", 11));
    Sandbox::commit_all(root);
    Sandbox::write(root + "/logo.png", std::string("\x89PNG\r\n\x1a\n\0\0\1", 11));
    Difference shown(root, "logo.png", 930, 300);
    save(shown.stage, "diff-picture");
}

TEST_CASE("picture: two given texts" * doctest::skip(!folder())) {
    Versions versions;
    versions.before = text::Text("# Bread\n\nFlour, water, salt.\nBake it for 40 minutes.\n");
    versions.now = text::Text("# Bread\n\nFlour, water, salt and time.\nBake it for 45 minutes.\nLet it rest.\n");
    DiffView view("/shop/recipes/bread.md", versions, "On disk", "Here");
    platform::settle();
    test::Stage stage([&view](bamboo::Ui& ui) { return view.build(ui); }, 930, 300);
    platform::settle();
    save(stage, "diff-two");
}
