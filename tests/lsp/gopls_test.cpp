// The whole way with a real server, when this computer has one.
#include "lsp/recipe.hpp"
#include "lsp/servers.hpp"
#include "lsp/window_loop.hpp"
#include "platform/process.hpp"

#include <doctest/doctest.h>

#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

using namespace guoi;
using namespace guoi::lsp;
namespace fs = std::filesystem;

namespace {

constexpr const char* kPrices = R"go(package main

// Order is what somebody wants to buy.
type Order struct{ Price, Count int }

// Total is the price of all of it.
func (o Order) Total(tax int) int { return o.Price*o.Count + tax }
)go";

constexpr const char* kMain = R"go(package main

import "fmt"

func main() {
	order := Order{Price: 3,   Count: 2}
	fmt.Println(order.Total(1), missing)
	_ = order.
}
)go";

// A home of its own: gopls and go keep their caches there.
struct Workshop {
    fs::path home = fs::temp_directory_path() / ("guoi-gopls-" + std::to_string(::getpid()));
    std::string old_home = std::getenv("HOME") ? std::getenv("HOME") : "";
    Workshop() {
        fs::create_directories(home / "shop");
        for (const auto& [name, value] : {std::pair{"HOME", home.string()}, {"XDG_CACHE_HOME", (home / "cache").string()}, {"XDG_CONFIG_HOME", (home / "config").string()},
                                          {"GOPATH", (home / "go").string()}, {"GOFLAGS", std::string("-modcacherw")}, {"GOPROXY", std::string("off")},
                                          {"GOTOOLCHAIN", std::string("local")}}) {
            ::setenv(name, value.c_str(), 1);
        }
        write("go.mod", "module shop\n\ngo 1.21\n");
        write("prices.go", kPrices);
        write("main.go", kMain);
    }
    ~Workshop() {
        ::setenv("HOME", old_home.c_str(), 1);
        for (const char* name : {"XDG_CACHE_HOME", "XDG_CONFIG_HOME", "GOPATH", "GOFLAGS", "GOPROXY", "GOTOOLCHAIN"}) ::unsetenv(name);
        std::error_code error; // a leftover in /tmp does no harm
        fs::remove_all(home, error);
    }
    Workshop(const Workshop&) = delete;
    Workshop& operator=(const Workshop&) = delete;
    void write(const std::string& name, const std::string& text) const { std::ofstream(home / "shop" / name) << text; }
    [[nodiscard]] std::string path(const std::string& name) const { return (home / "shop" / name).string(); }
};

std::vector<Recipe> only_gopls() {
    Recipe recipe;
    recipe.id = "gopls";
    recipe.name = "gopls";
    recipe.languages = {"go"};
    recipe.program = {"gopls"};
    recipe.roots = {"go.work", "go.mod"};
    return {recipe};
}

text::Position place_of(const text::Text& text, std::string_view words) {
    const std::size_t at = text.str().find(words);
    REQUIRE(at != std::string::npos);
    return text.position(at + words.size());
}

} // namespace

// Longer than usual: the server needs seconds to start, so it starts once and is
// asked everything one after the other.
TEST_CASE("gopls finds problems, suggests, explains, finds definitions, renames and formats" * doctest::skip(platform::find_program("gopls").empty() || platform::find_program("go").empty())) {
    test::WindowLoop loop;
    const Workshop shop;
    const std::vector<Recipe> recipes = only_gopls();
    syntax::Language go;
    go.id = "go";
    go.name = "Go";
    Servers servers((shop.home / "shop").string(), {[](const std::string&) {}, [] {}, {}}, &recipes);
    const text::Text text(kMain);
    const std::string file = shop.path("main.go");
    servers.opened(file, go, text);
    REQUIRE(loop.until([&] { return servers.info(go).state == State::ready; }, 20));

    REQUIRE(loop.until([&] { return servers.problems().contains(file); }, 20));
    const auto& problems = servers.problems().at(file);
    CHECK(std::any_of(problems.begin(), problems.end(), [](const editor::Mark& mark) { return mark.message.find("missing") != std::string::npos || mark.message.find("expected") != std::string::npos; }));

    std::optional<complete::Answer> suggested;
    complete::Question question{file, &go, text, place_of(text, "_ = order."), "", '.'};
    servers.suggestions()->ask(question, [&](complete::Answer answer) { suggested = std::move(answer); });
    REQUIRE(loop.until([&] { return suggested.has_value(); }));
    const auto total = std::find_if(suggested->items.begin(), suggested->items.end(), [](const complete::Item& item) { return item.label == "Total"; });
    REQUIRE(total != suggested->items.end());
    CHECK(total->kind == complete::ItemKind::method);

    std::optional<std::optional<Hover>> hover;
    servers.hover(file, place_of(text, "order.Tot"), [&](std::optional<Hover> answer) { hover = std::move(answer); });
    REQUIRE(loop.until([&] { return hover.has_value(); }));
    REQUIRE(hover->has_value());
    CHECK((*hover)->markdown.find("price of all of it") != std::string::npos);

    std::optional<std::vector<Place>> places;
    servers.definition(file, place_of(text, "order.Tot"), [&](std::vector<Place> answer) { places = std::move(answer); });
    REQUIRE(loop.until([&] { return places.has_value(); }));
    REQUIRE(places->size() == 1);
    CHECK(places->front().path == shop.path("prices.go"));
    CHECK(places->front().range.start == text::Position{6, 15});

    std::optional<std::optional<Signature>> signature;
    servers.signature(file, place_of(text, "order.Total("), [&](std::optional<Signature> answer) { signature = std::move(answer); });
    REQUIRE(loop.until([&] { return signature.has_value(); }));
    REQUIRE(signature->has_value());
    CHECK((*signature)->label.substr(static_cast<std::size_t>((*signature)->from), 7) == "tax int");

    // The file has to be in order for the last two.
    std::string mended = std::string(kMain);
    mended.replace(mended.find("\t_ = order.\n"), 12, "");
    mended.replace(mended.find(", missing"), 9, "");
    const auto [now, change] = text.apply({0, text.size(), mended});
    servers.changed(file, now, {change});
    REQUIRE(loop.until([&] { return !servers.problems().contains(file); }, 20));

    std::optional<std::string> name;
    servers.name_at(file, place_of(now, "order.Tot"), [&](std::optional<std::string> answer) { name = answer.value_or("nothing"); });
    REQUIRE(loop.until([&] { return name.has_value(); }));
    CHECK(*name == "Total");
    std::optional<std::vector<FileEdit>> edits;
    servers.rename(file, place_of(now, "order.Tot"), "Sum", [&](std::vector<FileEdit> answer, const std::string& problem) {
        CHECK(problem == "");
        edits = std::move(answer);
    });
    REQUIRE(loop.until([&] { return edits.has_value(); }));
    CHECK(edits->size() == 2);

    std::optional<std::vector<std::pair<text::Range, std::string>>> format;
    servers.format(file, 4, true, [&](std::vector<std::pair<text::Range, std::string>> answer) { format = std::move(answer); });
    REQUIRE(loop.until([&] { return format.has_value(); }));
    REQUIRE_FALSE(format->empty());

    servers.closed(file);
}
