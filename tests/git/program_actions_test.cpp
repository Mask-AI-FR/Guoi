// Each command that changes something waits for the yes to the programs that a
// folder brought along, and the yes has the word of what somebody pressed.
#include "git/repository.hpp"
#include "look/widgets.hpp"
#include "own_program.hpp"
#include "support/stage.hpp"

using namespace guoi;
using namespace guoi::git;

namespace {

using Names = std::vector<std::string>;

// A shop with a server, a second branch, and news on both sides. It is made once and
// copied for each command, because Git needs a while to make it.
struct Street {
    Sandbox box;
    Marks marks{box};

    Street() {
        const std::string root = box.repository("street/shop");
        const fs::path street = box.path / "street";
        box.git(street, {"init", "--quiet", "--bare", "server.git"});
        change(root, "bread");
        box.git(root, {"remote", "add", "origin", "../server.git"});
        box.git(root, {"push", "--quiet", "--set-upstream", "origin", "main"});
        box.git(root, {"switch", "--quiet", "--create", "cakes"});
        change(root, "cakes");
        box.git(root, {"switch", "--quiet", "--create", "news", "main"});
        box.write(root + "/opening.txt", "at seven\n");
        box.commit_all(root);
        box.git(root, {"push", "--quiet", "origin", "news:main"});
        box.git(root, {"switch", "--quiet", "main"});
        box.git(root, {"update-ref", "refs/remotes/origin/main", "main"}); // nobody told this shop yet
    }
    static void change(const std::string& folder, const std::string& what) {
        Sandbox::write(folder + "/menu.txt", what + "\n");
        Sandbox::commit_all(folder, "Sell " + what);
    }
    [[nodiscard]] std::string shop(const std::string& name) const {
        fs::copy(box.path / "street", box.path / name, fs::copy_options::recursive);
        return (box.path / name / "shop").string();
    }
    // The last thing: from now on Git starts something at nearly every step.
    void leave_programs(const std::string& root) const {
        for (const auto& mark : fs::directory_iterator(marks.folder)) fs::remove(mark);
        for (const char* hook : {"reference-transaction", "post-index-change"}) put_hook(root, hook, marks.command(hook));
    }
};

// All that a command of Git could change.
std::string everything(const std::string& root) {
    std::string out = Sandbox::read(root + "/.git/index") + Sandbox::read(root + "/menu.txt") + Sandbox::read(root + "/.git/HEAD");
    for (const Names& words : {Names{"for-each-ref"}, Names{"status", "--porcelain", "--branch"}}) {
        Names all = {"--no-optional-locks", "-c", "core.hooksPath=/dev/null"};
        all.insert(all.end(), words.begin(), words.end());
        out += Sandbox::git(root, all);
    }
    return out;
}

struct Window {
    std::shared_ptr<Repository> repository;
    test::Stage stage;

    explicit Window(const std::string& root)
        : repository(std::make_shared<Repository>(root, [] { platform::repaint(); })), stage([](bamboo::Ui& ui) { return bamboo::div().size_full().child(look::overlays(ui)); }, 700, 600) {
        look::close_overlays();
        repository->refresh();
        rest();
    }
    void rest() {
        platform::settle();
        stage.draw();
    }
};

struct Action {
    const char* words; // of the yes
    std::function<void(const std::string&)> before; // in this folder
    std::function<void(Repository&, Repository::Answer)> press;
};

const std::vector<Action>& actions() {
    const auto edit = [](const std::string& root) { Sandbox::write(root + "/menu.txt", "nothing\n"); };
    const auto remove = [](const std::string& root) { fs::remove(root + "/menu.txt"); };
    const auto nothing = [](const std::string&) {};
    const auto go_to_cakes = [](const std::string& root) { Sandbox::git(root, {"switch", "--quiet", "cakes"}); };
    // Both sides changed the same line, and somebody solved it already.
    const auto stop_a = [](const char* what) {
        return [what](const std::string& root) {
            Street::change(root, "pie");
            CHECK(Sandbox::attempt(root, {what, "cakes"}).code != 0);
            Sandbox::write(root + "/menu.txt", "cakes and pie\n");
        };
    };
    const auto commit = [](Repository& shop, Repository::Answer answer) { shop.commit("Close", {shop.root() + "/menu.txt"}, std::move(answer)); };
    static const std::vector<Action> all = {
        {"Commit", edit, commit},
        {"Finish the merge", stop_a("merge"), commit},
        {"Undo changes", edit, [](Repository& shop, Repository::Answer answer) { shop.undo_changes(shop.root() + "/menu.txt", std::move(answer)); }},
        {"Bring back", remove, [](Repository& shop, Repository::Answer answer) { shop.undo_changes(shop.root() + "/menu.txt", std::move(answer)); }},
        {"Go to the branch", nothing, [](Repository& shop, Repository::Answer answer) { shop.switch_to("cakes", std::move(answer)); }},
        {"Make branch", nothing, [](Repository& shop, Repository::Answer answer) { shop.create_branch("pies", std::move(answer)); }},
        {"Push", go_to_cakes, [](Repository& shop, Repository::Answer answer) { shop.push(std::move(answer)); }},
        {"Push as new branch", go_to_cakes, [](Repository& shop, Repository::Answer answer) { shop.push_as_new(std::move(answer)); }},
        {"Get new commits", nothing, [](Repository& shop, Repository::Answer answer) { shop.pull(std::move(answer)); }},
        {"Go on", stop_a("rebase"), [](Repository& shop, Repository::Answer answer) { shop.finish(std::move(answer)); }},
        {"Give up", stop_a("merge"), [](Repository& shop, Repository::Answer answer) { shop.give_up(std::move(answer)); }}};
    return all;
}

} // namespace

TEST_CASE("each command that changes something waits for the yes") {
    const Street street;
    for (const Action& action : actions()) {
        CAPTURE(std::string(action.words));
        const std::string root = street.shop(action.words);
        action.before(root);
        street.leave_programs(root);
        Window window(root);
        if (!window.stage.works()) return;
        const std::string before = everything(root);
        std::vector<Outcome> answers;
        action.press(*window.repository, [&answers](const Outcome& outcome) { answers.push_back(outcome); });
        window.rest();
        REQUIRE_MESSAGE(window.stage.shows("tells Git to start post-index-change and reference-transaction."), window.stage.words());
        CHECK(street.marks.all() == Names{});
        CHECK(everything(root) == before);
        CHECK(answers.empty());
        CHECK_FALSE(window.repository->working()); // the buttons are there again

        window.stage.click(action.words);
        window.rest();
        REQUIRE(answers.size() == 1);
        CHECK_MESSAGE(answers[0].good, answers[0].words);
        CHECK(street.marks.all() != Names{});
        CHECK(everything(root) != before);
    }
}

TEST_CASE("a name for commits is written without a question: Git starts nothing for it") {
    const Street street;
    const std::string root = street.shop("mine");
    street.leave_programs(root);
    Window window(root);
    std::string said = "nothing";
    window.repository->set_author("Bob", "bob@example.org", [&said](const Outcome& outcome) { said = outcome.good ? "good" : outcome.words; });
    window.rest();
    CHECK(said == "good");
    CHECK(street.marks.all() == Names{});
}

TEST_CASE("what waits behind a command goes on with it after a yes, and not at all without one") {
    const Street street;
    const std::string root = street.shop("mine");
    Sandbox::write(root + "/menu.txt", "bread and pie\n");
    Sandbox::git(root, {"switch", "--quiet", "--create", "pies"});
    street.leave_programs(root);
    Window window(root);
    if (!window.stage.works()) return;
    const std::string before = everything(root);
    Names done;
    const auto note = [&done](const std::string& what) { return [&done, what](const Outcome& outcome) { done.push_back(what + (outcome.good ? "" : ": " + outcome.words)); }; };
    const auto press_both = [&] {
        window.repository->commit("Sell pie", {root + "/menu.txt"}, note("commit"));
        window.repository->push(note("push"));
        window.rest();
    };
    press_both();
    REQUIRE_MESSAGE(window.stage.shows("Not now"), window.stage.words());
    window.stage.click("Not now");
    window.rest();
    CHECK(done == Names{});
    CHECK(everything(root) == before);
    CHECK_FALSE(window.repository->working());

    press_both();
    window.stage.click("Commit");
    window.rest();
    CHECK(done == Names{"commit", "push"});
    CHECK_FALSE(window.stage.shows("Not now"));
}
