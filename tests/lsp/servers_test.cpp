// All servers together: who is asked first, what is started, what is shown.
#include "lsp/servers.hpp"

#include "lsp/fake_server.hpp"
#include "lsp/own_folder.hpp"
#include "lsp/recipe.hpp"
#include "lsp/window_loop.hpp"
#include "settings/trust.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace guoi;
using namespace guoi::lsp;
namespace fs = std::filesystem;

namespace {

struct Shop {
    test::WindowLoop loop{10};
    test::OwnFolder own;
    test::Variable data{"XDG_DATA_HOME", (own.path() / "data").string()};
    test::Variable cache{"XDG_CACHE_HOME", (own.path() / "cache").string()};
    test::FakeServer fake;
    std::vector<Recipe> recipes;
    syntax::Language go;
    syntax::Language rust;
    int problem_changes = 0;

    Shop() {
        go.id = "go";
        go.name = "Go";
        rust.id = "rust";
        rust.name = "Rust";
        fs::create_directories(own.path() / "project");
    }
    Recipe& add(const std::string& id, const std::string& language) {
        Recipe recipe;
        recipe.id = recipe.home = id;
        recipe.name = id;
        recipe.languages = {language};
        recipe.program = fake.words("good");
        recipes.push_back(std::move(recipe));
        return recipes.back();
    }
    // Made on this computer, so that no test needs the internet.
    Recipe& add_buildable(const std::string& id, const std::string& language) {
        Recipe& recipe = add(id, language);
        recipe.program.clear();
        recipe.version = "1.0";
        recipe.from = "example.com";
        recipe.own = {"python3", "-I", "-S", "{home}/server.py", "good"};
        recipe.build = {"cp", fake.folder() + "/server.py", "{home}/server.py"};
        return recipe;
    }
    [[nodiscard]] std::string project() const { return (own.path() / "project").string(); }
    [[nodiscard]] std::string file(const std::string& name) const { return project() + "/" + name; }
    // One of several projects in the same folder, with its own packages.
    std::string add_project(const std::string& name) {
        const fs::path packages = own.path() / "project" / name / ".venv/lib/python3.12/site-packages";
        fs::create_directories(packages);
        std::ofstream(own.path() / "project" / name / "pyproject.toml");
        return packages.string();
    }
    [[nodiscard]] std::unique_ptr<Servers> open(const std::string& folder) {
        return std::make_unique<Servers>(folder, Servers::Hooks{[this](const std::string&) { ++problem_changes; }, [] {}, {}}, &recipes);
    }
    bool reaches(const Servers& servers, const syntax::Language& language, State state) {
        const bool there = loop.until([&] { return servers.info(language).state == state; });
        INFO("state " << static_cast<int>(servers.info(language).state) << ": " << servers.info(language).detail);
        CHECK(there);
        return there;
    }
    // What the "folders" server knows about the project of a file, as soon as the
    // file is open there.
    std::string packages_of(Servers& servers, const std::string& name) {
        const auto out = std::make_shared<std::string>();
        loop.until([&] {
            servers.hover(file(name), {0, 0}, [out](std::optional<Hover> answer) {
                if (answer) *out = answer->markdown;
            });
            loop.pass(0.02);
            return !out->empty();
        });
        return *out;
    }
};

const auto kSkip = doctest::skip(!test::FakeServer::possible());

} // namespace

TEST_CASE("a server that runs parts of a project waits for one yes per folder" * kSkip) {
    Shop shop;
    shop.add("careful", "rust").runs = "build.rs";
    {
        const auto servers = shop.open(shop.project());
        servers->opened(shop.file("a.rs"), shop.rust, text::Text("wrong"));
        REQUIRE(shop.reaches(*servers, shop.rust, State::asks));
        CHECK(servers->info(shop.rust).runs == "build.rs");
        shop.loop.pass(0.05);
        CHECK(servers->problems().empty()); // nothing was started
        servers->trust_project(shop.rust);
        REQUIRE(shop.reaches(*servers, shop.rust, State::ready));
        CHECK(shop.loop.until([&] { return servers->problems().contains(shop.file("a.rs")); }));
        // The list says which projects somebody works on.
        CHECK(fs::status(shop.own.path() / "data/guoi/trusted_folders.json").permissions() == fs::perms(0600));
    }
    fs::create_directories(shop.own.path() / "project" / "inside");
    const auto inside = shop.open(shop.project() + "/inside");
    inside->opened(shop.project() + "/inside/a.rs", shop.rust, text::Text("x"));
    CHECK(shop.reaches(*inside, shop.rust, State::ready)); // the yes is remembered and holds for all in it
    fs::create_directories(shop.own.path() / "project two");
    const auto other = shop.open((shop.own.path() / "project two").string());
    other->opened((shop.own.path() / "project two" / "a.rs").string(), shop.rust, text::Text("x"));
    CHECK(shop.reaches(*other, shop.rust, State::asks)); // "project" is only the start of its name
}

TEST_CASE("a yes that Git got for this folder starts the waiting server too" * kSkip) {
    Shop shop;
    shop.add("careful", "rust").runs = "build.rs";
    const auto servers = shop.open(shop.project());
    servers->opened(shop.file("a.rs"), shop.rust, text::Text("wrong"));
    REQUIRE(shop.reaches(*servers, shop.rust, State::asks));
    REQUIRE(settings::trust(shop.own.path() / "elsewhere")); // a yes for another folder changes nothing
    shop.loop.pass(0.05);
    CHECK(shop.reaches(*servers, shop.rust, State::asks));
    REQUIRE(settings::trust(shop.project()));
    CHECK(shop.reaches(*servers, shop.rust, State::ready));
}

TEST_CASE("one server is started for each language, with the files of that language" * kSkip) {
    Shop shop;
    shop.add("first", "go");
    shop.add("second", "rust");
    const auto servers = shop.open(shop.project());
    CHECK(servers->info(syntax::plain_text()).state == State::none);
    servers->opened(shop.file("a.go"), shop.go, text::Text("wrong"));
    servers->opened(shop.file("b.go"), shop.go, text::Text("fine"));
    REQUIRE(shop.reaches(*servers, shop.go, State::ready));
    REQUIRE(shop.loop.until([&] { return servers->problems().contains(shop.file("a.go")); }));
    std::optional<std::optional<Hover>> hover;
    servers->hover(shop.file("b.go"), {0, 0}, [&](std::optional<Hover> answer) { hover = std::move(answer); });
    REQUIRE(shop.loop.until([&] { return hover.has_value(); }));
    REQUIRE(hover->has_value());
    CHECK((*hover)->markdown == "fine");

    servers->set_enabled(false);
    CHECK(servers->info(shop.go).state == State::off);
    CHECK(servers->problems().empty());
    std::optional<std::vector<Place>> places;
    servers->definition(shop.file("b.go"), {0, 0}, [&](std::vector<Place> answer) { places = std::move(answer); });
    CHECK(shop.loop.until([&] { return places.has_value(); })); // nobody waits for an answer that never comes
    servers->set_enabled(true);
    CHECK(shop.reaches(*servers, shop.go, State::ready));
    CHECK(shop.loop.until([&] { return servers->problems().contains(shop.file("a.go")); }));
}

TEST_CASE("each project in a folder is known to its server, with its own packages" * kSkip) {
    Shop shop;
    Recipe& recipe = shop.add("python", "go");
    recipe.program = shop.fake.words("folders");
    recipe.roots = {"pyproject.toml"};
    recipe.settings = json::Value::object({{"tool", json::Value::object({{"paths", json::Value::array({"{python packages}"})}})}});
    const std::string one = shop.add_project("one");
    const std::string two = shop.add_project("two");
    const std::string three = shop.add_project("three");
    const auto servers = shop.open(shop.project());
    servers->opened(shop.file("one/a.go"), shop.go, text::Text("x"));
    servers->opened(shop.file("two/b.go"), shop.go, text::Text("x")); // comes while the server is still starting
    REQUIRE(shop.reaches(*servers, shop.go, State::ready));
    CHECK(shop.packages_of(*servers, "one/a.go") == one);
    CHECK(shop.packages_of(*servers, "two/b.go") == two);
    servers->opened(shop.file("three/c.go"), shop.go, text::Text("x"));
    CHECK(shop.packages_of(*servers, "three/c.go") == three);
    const std::string part = shop.add_project("three/part");
    servers->opened(shop.file("three/part/d.go"), shop.go, text::Text("x"));
    CHECK(shop.packages_of(*servers, "three/part/d.go") == part); // a part of a project may have its own
    CHECK(shop.packages_of(*servers, "three/c.go") == three);
}

TEST_CASE("servers that come together are installed, shown and removed as one" * kSkip) {
    Shop shop;
    shop.add_buildable("both", "go");
    shop.add_buildable("too", "rust").home = "both";
    const auto servers = shop.open(shop.project());
    servers->opened(shop.file("a.go"), shop.go, text::Text("wrong"));
    servers->opened(shop.file("a.rs"), shop.rust, text::Text("fine"));
    REQUIRE(shop.reaches(*servers, shop.go, State::missing));
    CHECK(servers->info(shop.go).install == "both 1.0 from example.com, built on this computer");
    CHECK_FALSE(servers->info(shop.go).ours);

    servers->install(shop.rust);
    CHECK(servers->info(shop.go).state == State::installing);
    CHECK(servers->info(shop.rust).state == State::installing);
    REQUIRE(shop.reaches(*servers, shop.go, State::ready));
    REQUIRE(shop.reaches(*servers, shop.rust, State::ready));
    CHECK(shop.loop.until([&] { return servers->problems().contains(shop.file("a.go")); }));
    CHECK(servers->info(shop.go).ours);
    const std::vector<Info> all = servers->all();
    REQUIRE(all.size() == 1);
    CHECK(all.front().languages.size() == 2);
    CHECK(fs::exists(shop.own.path() / "data" / "guoi" / "servers" / "both-1.0" / "server.py"));

    servers->remove("too");
    CHECK(shop.reaches(*servers, shop.go, State::missing));
    CHECK(servers->problems().empty());
    CHECK(fs::is_empty(shop.own.path() / "data" / "guoi" / "servers"));
}

TEST_CASE("a server that cannot be built says why, and leaves nothing behind" * kSkip) {
    Shop shop;
    shop.add_buildable("broken", "go").build = {"sh", "-c", "echo one >&2; echo 'no room left' >&2; exit 3"};
    const auto servers = shop.open(shop.project());
    servers->opened(shop.file("a.go"), shop.go, text::Text("x"));
    REQUIRE(shop.reaches(*servers, shop.go, State::missing));
    servers->install("broken");
    REQUIRE(shop.reaches(*servers, shop.go, State::missing));
    CHECK(servers->info(shop.go).detail == "It could not be built. It said: no room left");
    CHECK(fs::is_empty(shop.own.path() / "data" / "guoi" / "servers"));
}

TEST_CASE("an installation can be stopped" * kSkip) {
    Shop shop;
    shop.add_buildable("slow", "go").build = {"sleep", "60"};
    const auto servers = shop.open(shop.project());
    servers->install(shop.go);
    REQUIRE(shop.loop.until([&] { return servers->info(shop.go).detail.starts_with("Building"); }));
    servers->remove("slow");
    REQUIRE(shop.reaches(*servers, shop.go, State::missing));
    CHECK(servers->info(shop.go).detail == "Stopped.");
}
