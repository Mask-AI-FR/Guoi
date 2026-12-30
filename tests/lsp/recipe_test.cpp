#include "lsp/recipe.hpp"

#include "lsp/own_folder.hpp"
#include "platform/files.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

using namespace guoi;
using namespace guoi::lsp;
namespace fs = std::filesystem;

namespace {

const std::string kSha(64, 'a');

std::string install(const std::string& url, const std::string& sha, const std::string& more = R"("pack": "tar", "into": "", "strip": 1)") {
    return R"("install": {"version": "1.2", "from": "example.com", "needs": ["node 20", "git"], "downloads": [{"url": ")" + url + R"(", "sha256": ")" + sha +
           R"(", "bytes": 1500000, )" + more + "}]}";
}

std::string entry(const std::string& id, const std::string& rest) { return R"({"id": ")" + id + R"(", "name": "Some", "languages": ["go"], "own": ["node", "{home}/a.js"], )" + rest + "}"; }

std::vector<Recipe> read(const test::OwnFolder& own, const std::string& entries) {
    std::ofstream(own.path() / "servers.json") << R"({"servers": [)" << entries << "]}";
    return read_recipes(own.path() / "servers.json");
}

void write_program(const fs::path& path) {
    fs::create_directories(path.parent_path());
    std::ofstream(path) << "#!/bin/sh\necho some-server 23.1.4\n";
    fs::permissions(path, fs::perms::owner_all);
}

// True for every server of the list, whatever it is for.
void check_recipe(const Recipe& recipe) {
    CAPTURE(recipe.id);
    CHECK((recipe.can_install() || !recipe.elsewhere.empty())); // there is always something to say
    // A command to copy has no full stop.
    CHECK((recipe.elsewhere.empty() || recipe.elsewhere.ends_with('.') || recipe.elsewhere.find(" with: ") != std::string::npos));
    if (recipe.can_install()) CHECK((!recipe.version.empty() && !recipe.from.empty() && recipe.version.find("latest") == std::string::npos));
    if (!recipe.downloads.empty()) CHECK(recipe.own.size() >= 1);
}

} // namespace

TEST_CASE("every server of the list that comes with Guoi can be used") {
    const fs::path file = platform::resource_folder() / "languages" / "servers.json";
    const auto bytes = platform::read_file(file);
    REQUIRE(bytes);
    const auto all = json::parse(*bytes);
    REQUIRE(all);
    CHECK(recipes().size() == (*all)["servers"].items().size()); // none was left out
    std::map<std::string, std::string> server_of;
    for (const Recipe& recipe : recipes()) {
        check_recipe(recipe);
        for (const std::string& language : recipe.languages) CHECK_MESSAGE(server_of.emplace(language, recipe.id).second, language << " has two servers");
    }
    for (const char* id : {"python", "typescript", "javascript", "typescriptreact", "go", "rust", "c", "cpp", "html", "css", "scss", "json", "shellscript"}) {
        const Recipe* recipe = recipe_for(recipes(), syntax::language_by_id(id));
        CHECK_MESSAGE((recipe != nullptr && recipe->can_install()), id);
    }
}

TEST_CASE("a server that runs something of a project says so, and Guoi asks before it starts") {
    // Tried with prepared projects: the first three ran a program that a file of
    // the project names, as soon as somebody opened or formatted a file there.
    for (const char* id : {"vue", "buf", "cmake", "rust-analyzer", "astro", "prisma", "zls", "java", "csharp", "terraform", "php", "dart", "r", "odin"}) {
        const auto found = std::find_if(recipes().begin(), recipes().end(), [id](const Recipe& recipe) { return recipe.id == id; });
        REQUIRE_MESSAGE(found != recipes().end(), id);
        CHECK_MESSAGE(!found->runs.empty(), id);
    }
    // This one runs svelte.config.js of the project, unless it is told not to.
    const auto svelte = std::find_if(recipes().begin(), recipes().end(), [](const Recipe& recipe) { return recipe.id == "svelte"; });
    REQUIRE(svelte != recipes().end());
    CHECK((svelte->options.has("isTrusted") && !svelte->options["isTrusted"].as_bool(true)));
}

TEST_CASE("an entry with something wrong in it is left out or cannot be installed") {
    const test::OwnFolder own;
    CHECK(read(own, entry("good", install("https://example.com/a.tgz", kSha))).front().can_install());
    CHECK(read(own, entry("", install("https://example.com/a.tgz", kSha))).empty());
    CHECK(read(own, entry("../up", install("https://example.com/a.tgz", kSha))).empty());
    CHECK(read(own, entry("plain", install("http://example.com/a.tgz", kSha))).empty());
    CHECK(read(own, entry("short", install("https://example.com/a.tgz", "abc"))).empty());
    CHECK(read(own, entry("out", install("https://example.com/a.tgz", kSha, R"("pack": "tar", "into": "../../x")"))).empty());
    CHECK(read(own, entry("pack", install("https://example.com/a.tgz", kSha, R"("pack": "rar", "into": "")"))).empty());
    // It may still be in PATH.
    const auto in_path = read(own, entry("half", R"("program": ["some"], )" + install("http://example.com/a.tgz", kSha)));
    REQUIRE(in_path.size() == 1);
    CHECK_FALSE(in_path.front().can_install());
    std::ofstream(own.path() / "broken.json") << "{\"servers\": [";
    CHECK(read_recipes(own.path() / "broken.json").empty());
    CHECK(read_recipes(own.path() / "nothing.json").empty());
}

TEST_CASE("a server that comes with another one shares its download") {
    const test::OwnFolder own;
    const auto all = read(own, entry("first", install("https://example.com/a.tgz", kSha)) + "," + entry("second", R"("install": "first")") + "," + entry("lost", R"("program": ["x"], "install": "nobody")"));
    REQUIRE(all.size() == 3);
    CHECK(all[1].can_install());
    CHECK(home_of(all[0]) == home_of(all[1]));
    CHECK(all[1].download_size() == 1500000);
    REQUIRE(all[1].needs.size() == 2);
    CHECK((all[1].needs[0].program == "node" && all[1].needs[0].version == 20));
    CHECK((all[1].needs[1].program == "git" && all[1].needs[1].version == 0));
    CHECK_FALSE(all[2].can_install());
}

TEST_CASE("what a server needs is said when it is not there or too old") {
    const test::OwnFolder own;
    write_program(own.path() / "bin" / "some-server");
    const test::Variable path("PATH", (own.path() / "bin").string() + ":/usr/bin:/bin");
    Recipe recipe;
    CHECK(missing_need(recipe).empty());
    recipe.needs = {{"some-server", 0}, {"some-server", 23}};
    CHECK(missing_need(recipe).empty());
    recipe.needs.push_back({"some-server", 24});
    CHECK(missing_need(recipe) == "some-server 24 or newer");
    recipe.needs = {{"no-such-program", 0}};
    CHECK(missing_need(recipe) == "no-such-program");
    recipe.needs = {{"no-such-program", 3}};
    CHECK(missing_need(recipe) == "no-such-program 3 or newer");
}

TEST_CASE("a program asked for its version is told not to report that to its maker") {
    const test::OwnFolder own;
    const fs::path program = own.path() / "bin" / "some-sdk";
    write_program(program);
    std::ofstream(program) << "#!/bin/sh\n[ \"$DOTNET_CLI_TELEMETRY_OPTOUT\" = 1 ] && echo 11.0.1\n";
    const test::Variable path("PATH", program.parent_path().string() + ":/usr/bin:/bin");
    const test::Variable reports("DOTNET_CLI_TELEMETRY_OPTOUT", "0");
    Recipe recipe;
    recipe.needs = {{"some-sdk", 11}};
    CHECK(missing_need(recipe).empty());
}

TEST_CASE("our own copy of a server goes first, and one inside the project is never started") {
    const test::OwnFolder own;
    const test::Variable data("XDG_DATA_HOME", (own.path() / "data").string());
    const fs::path project = own.path() / "project";
    write_program(own.path() / "bin" / "some-server");
    write_program(project / "bin" / "some-server");
    Recipe recipe;
    recipe.id = recipe.home = "some";
    recipe.version = "1.2";
    recipe.program = {"some-server", "--stdio"};
    recipe.own = {"{home}/some-server", "--stdio", "--at={home}"};

    const std::string rest = ":/usr/bin:/bin";
    {
        const test::Variable path("PATH", (project / "bin").string() + rest);
        CHECK_FALSE(find_server(recipe, project).has_value());
        CHECK(find_server(recipe, own.path() / "another").has_value());
    }
    const test::Variable path("PATH", (own.path() / "bin").string() + rest);
    const auto in_path = find_server(recipe, project);
    REQUIRE(in_path.has_value());
    CHECK(in_path->words == std::vector<std::string>{(own.path() / "bin" / "some-server").string(), "--stdio"});
    CHECK(in_path->home.empty());

    const fs::path home = own.path() / "data" / "guoi" / "servers" / "some-1.2";
    CHECK(home_of(recipe) == home);
    write_program(home / "some-server");
    const auto ours = find_server(recipe, project);
    REQUIRE(ours.has_value());
    CHECK(ours->words == std::vector<std::string>{(home / "some-server").string(), "--stdio", "--at=" + home.string()});
    CHECK(ours->home == home.string());
}
