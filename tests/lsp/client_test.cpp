#include "lsp/client.hpp"

#include "lsp/answers.hpp"
#include "lsp/fake_server.hpp"
#include "lsp/own_folder.hpp"
#include "lsp/window_loop.hpp"

#include <doctest/doctest.h>

#include <sys/resource.h>

#include <algorithm>
#include <fstream>
#include <map>
#include <optional>
#include <string>

using namespace guoi;
using namespace guoi::lsp;

namespace {

struct Desk {
    test::WindowLoop loop;
    test::FakeServer server;
    std::map<std::string, std::vector<editor::Mark>> problems;
    std::vector<FileEdit> applied;
    std::shared_ptr<Client> client;
    std::string file;

    explicit Desk(const std::string& mode, float speed = 1) : loop(speed), file(server.folder() + "/a.txt") {
        Client::Setup setup;
        setup.name = "Fake";
        setup.launch.words = server.words(mode);
        setup.folder = server.folder();
        setup.settings = json::Value::object({{"a", json::Value::object({{"b", 7}})}});
        Client::Hooks hooks;
        hooks.changed = [] {};
        hooks.problems = [this](const std::string& path, std::vector<editor::Mark> marks) { problems[path] = std::move(marks); };
        hooks.apply = [this](const std::vector<FileEdit>& edits) { return applied = edits, true; };
        hooks.open_texts = [] { return std::map<std::string, text::Text>(); };
        client = std::make_shared<Client>(std::move(setup), std::move(hooks));
    }
    bool become_ready() {
        client->start();
        return loop.until([this] { return client->state() == State::ready; });
    }
    // What the server believes is in the file.
    std::optional<std::string> known(float seconds = 5) {
        std::optional<std::optional<std::string>> out;
        ask_known(seconds, out);
        REQUIRE(loop.until([&out] { return out.has_value(); }));
        return *out;
    }
    void ask_known(float seconds, std::optional<std::optional<std::string>>& out) {
        client->ask("textDocument/hover", client->about(file, {0, 0}), seconds, [](const Conversation::Params& result) { return (*result)["contents"].as_string(); },
                    [&out](std::optional<std::string> words) { out = std::move(words); });
    }
    json::Value given() {
        std::optional<json::Value> out;
        client->ask("test/given", {}, 5, [](const Conversation::Params& result) { return *result; }, [&out](std::optional<json::Value> result) { out = result.value_or(json::Value()); });
        REQUIRE(loop.until([&out] { return out.has_value(); }));
        return *out;
    }
    void edit(editor::Document& document, std::vector<text::Edit> edits) {
        const int listener = document.listen([this](const text::Text& now, const std::vector<text::Change>& changes) { client->change(file, now, changes); });
        document.apply(std::move(edits));
        document.forget(listener);
    }
};

const auto kSkip = doctest::skip(!test::FakeServer::possible());

} // namespace

TEST_CASE("a server hears about every change of an open file" * kSkip) {
    for (const char* mode : {"good", "whole", "pieces"}) {
        CAPTURE(mode);
        Desk desk(mode);
        editor::Document document(text::Text("é one\ntwo\n"));
        desk.client->open(desk.file, "text", document.text()); // before it is ready
        desk.edit(document, {{3, 3, "1"}});
        REQUIRE(desk.become_ready());
        CHECK(desk.known() == "é 1\ntwo\n");
        desk.edit(document, {{0, 2, "𝄞"}, {8, 0, "x\n"}});
        CHECK(desk.known() == document.text().str());
        document.undo();
        desk.client->change(desk.file, document.text(), {{0, 4, 2, {0, 0}, {0, 4}, {0, 2}}}); // does not add up on purpose
        CHECK(desk.known() == document.text().str());
        desk.client->close(desk.file);
        CHECK(desk.known() == "closed");
    }
}

TEST_CASE("problems arrive for the right words, and go when the server goes" * kSkip) {
    Desk desk("dies", 50);
    desk.client->open(desk.file, "text", text::Text("fine\nwrong\n"));
    REQUIRE(desk.become_ready());
    REQUIRE(desk.loop.until([&desk] { return desk.problems.contains(desk.file); }));
    REQUIRE(desk.problems[desk.file].size() == 1);
    CHECK(desk.problems[desk.file][0].range == text::Range{{1, 0}, {1, 5}});
    CHECK_FALSE(desk.known().has_value()); // it dies of this question
    CHECK(desk.problems[desk.file].empty());
}

TEST_CASE("a server that wants to be asked for problems is asked after each pause in typing" * kSkip) {
    Desk desk("wait", 20);
    const std::string other = desk.server.folder() + "/b.txt";
    editor::Document document(text::Text("fine\n"));
    desk.client->open(desk.file, "text", document.text());
    desk.client->open(other, "text", text::Text("wrong"));
    REQUIRE(desk.become_ready());
    REQUIRE(desk.loop.until([&] { return desk.problems[other].size() == 1; }));
    CHECK(desk.problems[desk.file].empty());
    desk.edit(document, {{0, 4, "wrong"}});
    REQUIRE(desk.loop.until([&] { return desk.problems[desk.file].size() == 1; }));
    CHECK(desk.problems[desk.file][0].range == text::Range{{0, 0}, {0, 5}});
    desk.edit(document, {{0, 5, "right"}});
    CHECK(desk.loop.until([&] { return desk.problems[desk.file].empty(); }));
    desk.client->close(other);
    CHECK(desk.problems[other].empty());
}

TEST_CASE("problems told and problems asked for are shown together" * kSkip) {
    Desk desk("both", 20);
    desk.client->open(desk.file, "text", text::Text("wrong\nodd\n"));
    REQUIRE(desk.become_ready());
    REQUIRE(desk.loop.until([&] { return desk.problems[desk.file].size() == 2; }));
    // The code and the list put them in order themselves.
    CHECK(desk.problems[desk.file][0].range.start.line + desk.problems[desk.file][1].range.start.line == 1);
}

TEST_CASE("a mistake that the server and its compiler both tell is shown once" * kSkip) {
    Desk desk("twice", 20);
    desk.client->open(desk.file, "text", text::Text("wrong\nfine\n"));
    REQUIRE(desk.become_ready());
    REQUIRE(desk.loop.until([&] { return !desk.problems[desk.file].empty() && desk.problems[desk.file].back().source == "fake"; }));
    CHECK(desk.given()["questions"].as_int() == 1); // all that was told before is read by now
    REQUIRE(desk.problems[desk.file].size() == 1);
    CHECK(desk.problems[desk.file][0].message == "a number is wanted here");
}

TEST_CASE("a server too busy to look for problems is asked again" * kSkip) {
    Desk desk("later", 20);
    desk.client->open(desk.file, "text", text::Text("odd"));
    REQUIRE(desk.become_ready());
    CHECK(desk.loop.until([&] { return desk.problems[desk.file].size() == 1; }));
    CHECK(desk.given()["questions"].as_int() == 2);
}

TEST_CASE("answers in the wrong order reach the right question" * kSkip) {
    Desk desk("swapped");
    desk.client->open(desk.file, "text", text::Text("words"));
    REQUIRE(desk.become_ready());
    std::optional<std::optional<std::string>> first;
    std::optional<std::optional<std::string>> second;
    desk.ask_known(5, first);
    desk.ask_known(5, second);
    REQUIRE(desk.loop.until([&] { return first && second; }));
    CHECK(*first == "the first one");
    CHECK(*second == "words");
}

TEST_CASE("nonsense does not disturb the conversation" * kSkip) {
    Desk desk("nonsense");
    desk.client->open(desk.file, "text", text::Text("words"));
    REQUIRE(desk.become_ready());
    CHECK(desk.known() == "words");
    CHECK(desk.client->state() == State::ready);
}

TEST_CASE("no answer, a refusal and a cancelled question all give nothing, once" * kSkip) {
    Desk deaf("deaf", 50);
    deaf.client->open(deaf.file, "text", text::Text("words"));
    REQUIRE(deaf.become_ready());
    CHECK_FALSE(deaf.known(3).has_value());
    int answers = 0;
    const int question = deaf.client->ask("textDocument/hover", deaf.client->about(deaf.file, {0, 0}), 3, [](const Conversation::Params&) { return 1; }, [&answers](std::optional<int>) { ++answers; });
    deaf.client->cancel(question);
    deaf.loop.pass(0.2); // longer than the time limit on this clock
    CHECK(answers == 1);

    Desk refuses("refuses");
    REQUIRE(refuses.become_ready());
    std::string reason;
    refuses.client->ask("textDocument/hover", {}, 3, [](const Conversation::Params&) { return 1; }, [&](std::optional<int>) { reason = refuses.client->refusal(); });
    CHECK(refuses.loop.until([&reason] { return !reason.empty(); }));
    CHECK(reason == "no");
    CHECK(refuses.client->refusal().empty());
}

TEST_CASE("a server that stops is started again, and knows the open files" * kSkip) {
    Desk desk("dies", 50);
    desk.client->open(desk.file, "text", text::Text("wrong"));
    REQUIRE(desk.become_ready());
    for (int stop = 1; stop <= 3; ++stop) {
        CHECK_FALSE(desk.known().has_value());
        CHECK(desk.client->state() == State::starting);
        REQUIRE(desk.loop.until([&desk] { return desk.client->state() == State::ready; }));
        REQUIRE(desk.loop.until([&desk] { return desk.problems[desk.file].size() == 1; }));
    }
    // The fourth time is once too often.
    CHECK_FALSE(desk.known().has_value());
    CHECK(desk.client->state() == State::failed);
    CHECK(desk.client->detail() == "Fake stopped 4 times. It said: out of luck");
    CHECK_FALSE(desk.known().has_value());
}

TEST_CASE("a server that cannot start says why" * kSkip) {
    Desk desk("never", 50);
    desk.client->start();
    REQUIRE(desk.loop.until([&desk] { return desk.client->state() == State::failed; }));
    CHECK(desk.client->detail().ends_with("fatal: cannot start"));

    Desk missing("good", 50);
    Client::Setup setup;
    setup.name = "Nothing";
    setup.launch.words = {"/no/such/program"};
    setup.folder = missing.server.folder();
    const auto client = std::make_shared<Client>(setup, Client::Hooks{[] {}, [](const std::string&, std::vector<editor::Mark>) {}, {}, {}});
    client->start();
    CHECK(missing.loop.until([&client] { return client->state() == State::failed; }));
}

TEST_CASE("a server that never says hello is given up" * kSkip) {
    Desk desk("silent", 200);
    desk.client->start();
    CHECK(desk.loop.until([&desk] { return desk.client->state() == State::failed; }));
}

TEST_CASE("what a server asks is answered" * kSkip) {
    Desk desk("asks");
    REQUIRE(desk.become_ready());
    json::Value given = desk.given();
    REQUIRE(desk.loop.until([&] { return given = desk.given(), given.has("6"); }));
    CHECK(json::dump(given["1"]) == R"([7,null,{"a":{"b":7}}])");
    CHECK(given["2"].is_null());
    CHECK(given["3"]["code"].as_int() == -32601);
    CHECK(given["4"].is_null());
    CHECK(given["5"].items().size() == 1);
    CHECK(given["6"].is_null());
    CHECK(json::dump(given["settings"]) == R"({"settings":{"a":{"b":7}}})");
}

TEST_CASE("a file that changed on disk is reported when the server cares about it" * kSkip) {
    Desk desk("asks");
    REQUIRE(desk.become_ready());
    REQUIRE(desk.loop.until([&] { return desk.given().has("2"); }));
    std::ofstream(desk.file) << "here";
    desk.client->files_changed({desk.file, desk.server.folder() + "/gone.txt", desk.server.folder() + "/other.png"});
    json::Value given;
    REQUIRE(desk.loop.until([&] { return given = desk.given(), given.has("changed"); }));
    REQUIRE(given["changed"]["changes"].items().size() == 2);
    CHECK(given["changed"]["changes"].items()[0]["type"].as_int() == 2);
    CHECK(given["changed"]["changes"].items()[1]["type"].as_int() == 3);
}

TEST_CASE("a server may change files of the project, but no others" * kSkip) {
    const auto edit = [](Desk& desk, const std::string& path) {
        REQUIRE(desk.become_ready());
        std::ofstream(desk.file) << "one two";
        const json::Value change = *json::parse(R"([{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":3}},"newText":"1"}])");
        desk.client->ask("test/edit", json::Value::object({{"changes", json::Value::object({{"file://" + path, change}})}}), 5, [](const Conversation::Params&) { return 0; }, [](std::optional<int>) {});
        json::Value given;
        REQUIRE(desk.loop.until([&] { return given = desk.given(), given.has("50"); }));
        return given["50"]["applied"].as_bool();
    };
    Desk outside("good");
    CHECK_FALSE(edit(outside, "/etc/hosts"));
    CHECK(outside.applied.empty());
    Desk around("good");
    CHECK_FALSE(edit(around, around.server.folder() + "/../hosts"));
    CHECK(around.applied.empty());
    Desk inside("good");
    CHECK(edit(inside, inside.file));
    REQUIRE(inside.applied.size() == 1);
    CHECK(inside.applied[0].edits[0] == std::pair<text::Range, std::string>{{{0, 0}, {0, 3}}, "1"});
}

TEST_CASE("what a server is busy with is told in one line" * kSkip) {
    Desk desk("busy");
    REQUIRE(desk.become_ready());
    CHECK(desk.loop.until([&desk] { return desk.client->detail() == "Loading: packages 40 %"; }));
}

TEST_CASE("what keeps a server from helping well is told until it is over" * kSkip) {
    Desk desk("unwell");
    REQUIRE(desk.become_ready());
    REQUIRE(desk.loop.until([&desk] { return !desk.client->complaint().empty(); }));
    CHECK(desk.client->complaint() == "A part of the language is missing.\nInstall it.");
    editor::Document document(text::Text("one"));
    desk.client->open(desk.file, "text", document.text());
    desk.edit(document, {{0, 3, "two"}});
    CHECK(desk.loop.until([&desk] { return desk.client->complaint().empty(); }));
}

TEST_CASE("a server steps back while the computer is busy" * kSkip) {
    Desk desk("good");
    REQUIRE(desk.become_ready());
    CHECK(desk.given()["nice"].as_int() == std::max(5, ::getpriority(PRIO_PROCESS, 0)));
}

TEST_CASE("a server made with .NET is told not to report its start to anybody" * kSkip) {
    const test::Variable reports("DOTNET_CLI_TELEMETRY_OPTOUT", "0");
    Desk desk("good");
    REQUIRE(desk.become_ready());
    CHECK(desk.given()["no reports"].as_string() == "1");
}

TEST_CASE("leaving a server never takes long, even when it does not listen" * kSkip) {
    Desk desk("stubborn");
    REQUIRE(desk.become_ready());
    const auto start = std::chrono::steady_clock::now();
    desk.client.reset();
    CHECK(std::chrono::steady_clock::now() - start < std::chrono::milliseconds(50));
}

TEST_CASE("files a server wants to hear about are found by its patterns") {
    CHECK(matches_glob("**/*.{go,mod}", "a/b/c.go"));
    CHECK(matches_glob("**/*.{go,mod}", "go.mod"));
    CHECK_FALSE(matches_glob("**/*.{go,mod}", "a.god"));
    CHECK(matches_glob("*.py", "a.py"));
    CHECK_FALSE(matches_glob("*.py", "b/a.py"));
    CHECK(matches_glob("src/**/x[0-9].?s", "src/a/b/x7.ts"));
    CHECK_FALSE(matches_glob("src/**/x[!0-9].?s", "src/a/b/x7.ts"));
    CHECK(matches_glob("**", "any/thing"));
    CHECK_FALSE(matches_glob("{a", "a"));
    CHECK_FALSE(matches_glob("[a", "a"));
    // Would take for ever without a limit.
    CHECK_FALSE(matches_glob("**a**a**a**a**a**a**a**a**a**b", std::string(200, 'a')));
}
