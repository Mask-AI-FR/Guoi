#include "project/index.hpp"
#include "support.hpp"

#include <algorithm>
#include <vector>

using namespace guoi;
using namespace guoi::project;
using guoi::test::Project;

namespace {

struct Finder {
    Project project;
    std::unique_ptr<Index> index;

    explicit Finder(const std::vector<std::string>& names) {
        for (const std::string& name : names) project.write(name);
        index = std::make_unique<Index>(project.path.string(), nullptr);
        platform::settle();
    }

    std::vector<Index::Found> all(const std::string& typed, int most = 20) const {
        std::vector<Index::Found> out;
        index->find(typed, most, [&out](std::vector<Index::Found> found) { out = std::move(found); });
        platform::settle();
        return out;
    }

    std::string operator()(const std::string& typed, int most = 20) const {
        std::string out;
        for (const auto& one : all(typed, most)) out += (out.empty() ? "" : " ") + one.shown;
        return out;
    }

    // "[App].[t]sx": the letters that get marked.
    std::string marked(const std::string& typed) const {
        const auto found = all(typed, 1);
        if (found.empty()) return {};
        std::string out;
        std::size_t next = 0;
        bool inside = false;
        for (std::size_t i = 0; i <= found[0].shown.size(); ++i) {
            const bool hit = next < found[0].places.size() && found[0].places[next] == static_cast<int>(i);
            if (hit) ++next;
            if (hit != inside) out += hit ? "[" : "]";
            inside = hit;
            if (i < found[0].shown.size()) out += found[0].shown[i];
        }
        return out;
    }
};

} // namespace

TEST_CASE("a few letters find a file, the best one first") {
    const Finder find({"web/src/App.tsx", "web/src/apply_patch.ts", "web/src/wrapper.test.ts", "docs/happy.txt", "app/main.py", "map/print.txt"});
    CHECK(find("appt", 1) == "web/src/App.tsx");
    CHECK(find.marked("appt") == "web/src/[App].[t]sx");
    CHECK(find("app", 5) == "web/src/App.tsx web/src/apply_patch.ts docs/happy.txt web/src/wrapper.test.ts app/main.py");
    CHECK(find("xyz").empty());
}

TEST_CASE("an exact name comes before a longer one, and a name before a folder") {
    const Finder find({"test/run.py", "src/test.py", "src/test_utils.py", "src/test", "latest.py", "a/b/c/test.py"});
    CHECK(find("test") == "src/test src/test.py a/b/c/test.py src/test_utils.py latest.py test/run.py");
    CHECK(find("test.py", 2) == "src/test.py a/b/c/test.py");
}

TEST_CASE("starts of words count more than letters in the middle") {
    const Finder find({"FooterBar.css", "football.css", "offbeat.css", "foo_bar.css"});
    CHECK(find("fb") == "foo_bar.css FooterBar.css offbeat.css football.css");
    CHECK(find.marked("fb") == "[f]oo_[b]ar.css");
    const Finder servers({"httpstat.cpp", "HTTPServer.cpp"}); // the last big letter begins the next word
    CHECK(servers("hs") == "HTTPServer.cpp httpstat.cpp");
}

TEST_CASE("folders help when they are typed too") {
    const Finder find({"shop/orders/index.ts", "shop/users/index.ts", "admin/orders/index.ts", "order_index.md"});
    CHECK(find("shop/ind") == "shop/users/index.ts shop/orders/index.ts");
    CHECK(find("orders index", 1) == "shop/orders/index.ts");
    CHECK(find("index admin", 1) == "admin/orders/index.ts");
    CHECK(find.marked("users index") == "shop/[users]/[index].ts");
}

TEST_CASE("big letters and accents make no difference") {
    const Finder find({"Menu/Crème Brûlée.md", "menu/plain.md"});
    CHECK(find("creme brulee") == "Menu/Crème Brûlée.md");
    CHECK(find("CRÈME") == "Menu/Crème Brûlée.md");
    CHECK(find.marked("bru") == "Menu/Crème [Brû]lée.md");
}

TEST_CASE("a line number at the end does not disturb") {
    const Finder find({"app.py", "app2.py"});
    CHECK(find("app.py:12", 1) == "app.py");
    CHECK(find("app2.py:12:4") == "app2.py");
    CHECK(find("app2.py:") == "app2.py");
}

TEST_CASE("a path that was copied somewhere else finds its file") {
    const Finder find({"src/app.py", "src/old/app.py", "tests/src/app.py", "map.py"});
    CHECK(find(find.project.full("src/app.py"), 1) == "src/app.py");
    CHECK(find(find.project.full("src/old/app.py")) == "src/old/app.py");
    CHECK(find("./src/app.py", 1) == "src/app.py");
    CHECK(find.marked("./map") == "[map].py");
    CHECK(find(find.project.full("src/other.py")).empty());
}

TEST_CASE("a very long path finds just its file") {
    const std::string folder = "server/src/main/java/com/example/bakery/orders/deliveries/planning/services/implementation/";
    const Finder find({folder + "DeliveryPlanningServiceImplementation.java", folder + "DeliveryPlanningServiceImplementationTest.java",
                       folder + "a.java", folder + "DeliveryService.java"});
    CHECK(find(folder + "DeliveryPlanningServiceImplementationTest.java") == folder + "DeliveryPlanningServiceImplementationTest.java");
    CHECK(find(folder + "DeliveryService.java", 1) == folder + "DeliveryService.java");
}

TEST_CASE("a whole text that is pasted by mistake does no harm") {
    const Finder find({"one.txt", "two.txt"});
    std::string text;
    for (int i = 0; i < 20'000; ++i) text += "one ";
    CHECK(find(text) == "one.txt");
    CHECK(find(std::string(2'000'000, 'o')).empty());
}

TEST_CASE("asking for a few files gives the first ones of all") {
    std::vector<std::string> names;
    for (const char* folder : {"", "shop/", "shop/orders/", "web/src/", "web/src/parts/", "docs/old/"}) {
        for (const char* name : {"index.ts", "order_list.tsx", "OrderList.css", "readme.md", "src.txt", "shop.py", "view.py", "viewer.py", "latest_orders.sql", "list.ts"}) {
            names.push_back(std::string(folder) + name);
        }
    }
    const Finder find(names);
    for (const char* name : {"docs/old/latest_orders.sql", "web/src/parts/viewer.py", "shop/orders/order_list.tsx"}) find.index->opened(find.project.full(name));
    for (const char* typed : {"o", "li", "ord", "vie", "view.py", "src/", "shop/ord", "orders list", "list o r", "web", "lo"}) {
        CAPTURE(typed);
        const auto all = find.all(typed, 1000);
        CHECK(all.size() > 3);
        for (const std::size_t most : {std::size_t{1}, std::size_t{3}, std::size_t{10}}) {
            const auto few = find.all(typed, static_cast<int>(most));
            REQUIRE(few.size() == std::min(most, all.size()));
            for (std::size_t i = 0; i < few.size(); ++i) CHECK(few[i].shown == all[i].shown);
        }
    }
}

TEST_CASE("a file opened a moment ago comes a little higher") {
    const Finder find({"a/view.py", "b/view.py", "c/view.py", "c/viewer.py", "top.md"});
    CHECK(find("view", 1) == "a/view.py");
    find.index->opened(find.project.full("c/view.py"));
    CHECK(find("view", 2) == "c/view.py a/view.py");
    // Not so much that a worse name wins.
    find.index->opened(find.project.full("c/viewer.py"));
    CHECK(find("view", 1) == "c/view.py");
    CHECK(find("", 3) == "c/viewer.py c/view.py top.md");
}

TEST_CASE("a file opened a moment ago comes higher too when better ones were looked at before it") {
    const std::string opened = "shop/my-rather-long-name-for-one-more-good-view.py";
    const Finder find({"shop/a-view.py", opened, "shop/z-view.py"});
    CHECK(find("vi shop", 1) == "shop/a-view.py");
    find.index->opened(find.project.full(opened));
    CHECK(find("vi shop", 1) == opened);
}

TEST_CASE("only the newest question gets an answer") {
    const Finder find({"one.txt", "two.txt"});
    std::string answers;
    for (const char* typed : {"one", "txt", "two"}) {
        find.index->find(typed, 5, [&answers](const auto& found) { answers += found.at(0).shown; });
    }
    platform::settle();
    CHECK(answers == "two.txt");
}
