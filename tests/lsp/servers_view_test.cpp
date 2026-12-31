// The line in the status bar, its questions, and the page with all servers.
#include "lsp/servers_view.hpp"

#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "lsp/desk.hpp"
#include "lsp/offers.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace guoi;
using namespace guoi::lsp;
namespace fs = std::filesystem;

namespace {

struct Bar {
    test::OwnFolder own;
    test::Variable data{"XDG_DATA_HOME", (own.path() / "data").string()};
    test::Variable cache{"XDG_CACHE_HOME", (own.path() / "cache").string()};
    test::FakeServer fake;
    std::vector<Recipe> recipes;
    const syntax::Language& python = syntax::language_by_id("python");
    bool page = false;
    int told = 0; // how often the window was told to draw again
    std::unique_ptr<test::Stage> stage;
    std::unique_ptr<Servers> servers;

    Bar() {
        look::close_overlays();
        stage = std::make_unique<test::Stage>([this](bamboo::Ui& ui) {
            bamboo::Element out = bamboo::div().size_full().flex_col().p(12).bg(look::tokens().frame);
            if (servers && page) out.child(look::scroll_area("page").child(servers_page(ui, *servers)));
            if (servers && !page) {
                const std::optional<ServerLine> line = server_line(ui, *servers, python);
                bamboo::Element part = bamboo::div().flex_row().child(look::label(line ? line->words : "nothing to say", look::tokens().soft));
                if (line && line->click) part.on_click(line->click);
                out.child(std::move(part));
            }
            return out.child(look::overlays(ui));
        });
    }
    ~Bar() {
        servers.reset();
        stage.reset();
        platform::settle();
    }
    Recipe& add(const std::string& id, const std::string& language) {
        Recipe recipe;
        recipe.id = recipe.home = id;
        recipe.name = "Helper";
        recipe.languages = {language};
        recipes.push_back(std::move(recipe));
        return recipes.back();
    }
    // Made on this computer, so that no test needs the internet.
    Recipe& add_buildable(const std::string& id, const std::string& language) {
        Recipe& recipe = add(id, language);
        recipe.version = "1.0";
        recipe.from = "example.com";
        recipe.own = {"python3", "-I", "-S", "{home}/server.py", "good"};
        recipe.build = {"cp", fake.folder() + "/server.py", "{home}/server.py"};
        return recipe;
    }
    void open() {
        const std::string folder = (own.path() / "project").string();
        fs::create_directories(folder);
        servers = std::make_unique<Servers>(folder, Servers::Hooks{[](const std::string&) { platform::repaint(); }, [this] { ++told, platform::repaint(); }, {}}, &recipes);
        servers->opened(folder + "/a.py", python, text::Text("wrong\n"));
        stage->draw();
    }
    bool sees(const std::string& words) {
        const bool there = test::until(*stage, [&] { return stage->shows(words); });
        INFO("on the screen: " << stage->words());
        CHECK(there);
        return there;
    }
};

const auto kSkip = doctest::skip(!test::FakeServer::possible());

} // namespace

TEST_CASE("the line in the status bar asks first, and only Install brings something" * kSkip) {
    Bar bar;
    if (!bar.stage->works()) return;
    bar.add_buildable("asks-first", "python");
    bar.open();
    REQUIRE(bar.sees("Get smart help for Python"));
    REQUIRE(bar.stage->click("Get smart help for Python"));
    REQUIRE(bar.stage->shows("Get smart help for Python?"));
    CHECK(bar.stage->shows("This downloads Helper 1.0 from example.com, built on this computer, into Guoi's own folder."));
    CHECK_FALSE(fs::exists(bar.own.path() / "data" / "guoi" / "servers" / "asks-first-1.0"));
    REQUIRE(bar.stage->click("Install"));
    CHECK(bar.sees("nothing to say"));
    CHECK(test::until(*bar.stage, [&] { return bar.servers->info(bar.python).state == State::ready; }));
    CHECK(fs::exists(bar.own.path() / "data" / "guoi" / "servers" / "asks-first-1.0" / "server.py"));
}

TEST_CASE("a question that is still there when its project is closed does nothing" * kSkip) {
    Bar bar;
    if (!bar.stage->works()) return;
    bar.add_buildable("too-late", "python");
    bar.open();
    REQUIRE(bar.sees("Get smart help for Python"));
    bar.stage->click("Get smart help for Python");
    bar.servers.reset();
    REQUIRE(bar.stage->click("Install"));
    CHECK_FALSE(bar.stage->shows("Get smart help for Python?"));
    CHECK_FALSE(fs::exists(bar.own.path() / "data" / "guoi" / "servers" / "too-late-1.0"));
}

TEST_CASE("after Not now the line is gone, and a command still brings the question back" * kSkip) {
    Bar bar;
    if (!bar.stage->works()) return;
    bar.add_buildable("not-now", "python");
    bar.open();
    REQUIRE(bar.sees("Get smart help for Python"));
    bar.stage->click("Get smart help for Python");
    REQUIRE(bar.stage->click("Not now"));
    CHECK(bar.stage->shows("nothing to say"));
    offer(*bar.servers, bar.python);
    bar.stage->draw();
    CHECK(bar.stage->shows("Get smart help for Python?"));
    bar.stage->press(keys::kEscape);
    CHECK(bar.servers->info(bar.python).state == State::missing);
}

TEST_CASE("a broken installation says what happened, and can be tried again" * kSkip) {
    Bar bar;
    if (!bar.stage->works()) return;
    bar.add_buildable("no-room", "python").build = {"sh", "-c", "echo 'no room left' >&2; exit 3"};
    bar.open();
    REQUIRE(bar.sees("Get smart help for Python"));
    bar.servers->install("no-room");
    REQUIRE(bar.sees("Smart help for Python could not be installed"));
    bar.stage->click("Smart help for Python could not be installed");
    CHECK(bar.stage->shows("It said: no room left"));
    CHECK(bar.stage->shows("Try again"));
}

TEST_CASE("an installation at work shows what it does, and a click can stop it" * kSkip) {
    Bar bar;
    if (!bar.stage->works()) return;
    bar.add_buildable("takes-long", "python").build = {"sleep", "60"};
    bar.open();
    REQUIRE(bar.sees("Get smart help for Python"));
    bar.servers->install("takes-long");
    REQUIRE(bar.sees("Building"));
    REQUIRE(bar.stage->click("Building"));
    REQUIRE(bar.stage->click("Stop"));
    CHECK(bar.sees("Smart help for Python could not be installed"));
}

TEST_CASE("a server that runs parts of the project starts after one yes" * kSkip) {
    Bar bar;
    if (!bar.stage->works()) return;
    Recipe& recipe = bar.add("runs-things", "python");
    recipe.program = bar.fake.words("good");
    recipe.runs = "the file setup.py of this project";
    bar.open();
    REQUIRE(bar.sees("Start smart help for Python"));
    bar.stage->click("Start smart help for Python");
    CHECK(bar.stage->shows("It runs the file setup.py of this project."));
    CHECK(bar.servers->problems().empty());
    REQUIRE(bar.stage->click("Start"));
    CHECK(bar.sees("nothing to say"));
}

TEST_CASE("the page asks for a yes only when a file waits for it, and can remove the server until then" * kSkip) {
    Bar bar;
    if (!bar.stage->works()) return;
    bar.add_buildable("runs-later", "rust").runs = "the file build.rs of this project";
    bar.page = true;
    bar.open();
    bar.servers->install("runs-later");
    REQUIRE(bar.sees("Remove"));
    CHECK_FALSE(bar.stage->shows("waits for your yes"));
    const std::string file = (bar.own.path() / "project" / "a.rs").string();
    bar.servers->opened(file, syntax::language_by_id("rust"), text::Text("x"));
    CHECK(bar.sees("Helper 1.0 waits for your yes, because it runs parts of this project"));
    CHECK(bar.stage->shows("Start"));
    const int told = bar.told;
    bar.servers->closed(file);
    CHECK(bar.told > told); // or the page would go on asking
    bar.stage->draw();
    CHECK(bar.stage->shows("Remove"));
}

TEST_CASE("smart help that stopped says why, and starts again after a click" * kSkip) {
    Bar bar;
    if (!bar.stage->works()) return;
    // It fails for as long as this file is there.
    const std::string broken = (bar.own.path() / "broken").string();
    std::ofstream(broken) << "x";
    std::vector<std::string> program = {"sh", "-c", "if [ -e \"$0\" ]; then echo 'fatal: no memory' >&2; exit 3; fi; exec \"$@\"", broken};
    for (const std::string& word : bar.fake.words("good")) program.push_back(word);
    bar.add("starts-later", "python").program = program;
    bar.open();
    REQUIRE(bar.sees("Smart help for Python stopped"));
    bar.stage->click("Smart help for Python stopped");
    CHECK(bar.stage->shows("fatal: no memory"));
    fs::remove(broken);
    REQUIRE(bar.stage->click("Start again"));
    CHECK(test::until(*bar.stage, [&] { return bar.servers->info(bar.python).state == State::ready; }));
}

TEST_CASE("a server that works for a while says so, and one with a complaint too" * kSkip) {
    for (const std::string mode : {"busy", "complains"}) {
        Bar bar;
        if (!bar.stage->works()) return;
        bar.add("at-work-" + mode, "python").program = bar.fake.words(mode);
        bar.open();
        REQUIRE(test::until(*bar.stage, [&] { return bar.servers->info(bar.python).state == State::ready; }));
        if (mode == "busy") {
            CHECK(bar.sees("Smart help is busy, 40 %"));
            continue;
        }
        REQUIRE(bar.sees("Smart help for Python reports a problem"));
        REQUIRE(bar.stage->click("Smart help for Python reports a problem"));
        CHECK(bar.stage->shows("The project file is broken."));
        bar.stage->press(keys::kEscape);
        CHECK(bar.stage->shows("nothing to say")); // once is enough
    }
}

TEST_CASE("the page installs, removes, and says where the others come from" * kSkip) {
    Bar bar;
    if (!bar.stage->works()) return;
    bar.add_buildable("on-the-page", "python");
    Recipe& elsewhere = bar.add("from-ruby", "ruby");
    elsewhere.program = {"no-such-server"};
    elsewhere.elsewhere = "Get it with: gem install something";
    bar.page = true;
    bar.open();
    REQUIRE(bar.sees("Helper 1.0 from example.com, built on this computer"));
    CHECK(bar.stage->shows("Get it with: gem install something"));
    REQUIRE(bar.stage->click("Install"));
    REQUIRE(bar.sees("Remove"));
    CHECK(bar.stage->shows("Helper 1.0"));
    REQUIRE(bar.stage->click("Remove"));
    // Waiting for "Install" would not wait: the sentence at the top of the page has that word all the time.
    CHECK(test::until(*bar.stage, [&] { return !bar.stage->shows("Remove"); }));
    CHECK(bar.sees("Install"));
    CHECK(fs::is_empty(bar.own.path() / "data" / "guoi" / "servers"));
}

TEST_CASE("pictures of the page of all servers and of the questions" * doctest::skip()) {
    for (const auto shade : {look::Shade::dark, look::Shade::light}) {
        look::choose(shade, look::Accent::green);
        const std::string name = shade == look::Shade::dark ? "dark" : "light";
        Bar bar;
        REQUIRE(bar.stage->works());
        bar.servers = std::make_unique<Servers>(bar.own.path().string(), Servers::Hooks{[](const std::string&) {}, [] { platform::repaint(); }, {}});
        bar.page = true;
        bar.stage->resize(720, 2900);
        test::until(*bar.stage, [&, turn = 0]() mutable { return ++turn > 100; });
        bar.stage->save("pictures/servers-" + name + ".png");
        bar.page = false;
        bar.stage->resize(900, 600);
        bar.servers->opened((bar.own.path() / "a.py").string(), bar.python, text::Text("x"));
        REQUIRE(bar.sees("Get smart help for Python"));
        bar.stage->click("Get smart help for Python");
        bar.stage->save("pictures/question-install-" + name + ".png");
        look::close_overlays();
        const syntax::Language& rust = syntax::language_by_id("rust");
        Info info;
        info.id = "rust-analyzer";
        info.runs = "build.rs and the macros of this project and of what it uses";
        ask_to_trust(*bar.servers, info, rust.name);
        bar.stage->draw();
        bar.stage->save("pictures/question-trust-" + name + ".png");
    }
    look::choose(look::Shade::dark, look::Accent::green);
}
