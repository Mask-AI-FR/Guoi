#include "complete/session.hpp"

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

using namespace guoi;
using namespace guoi::complete;

namespace {

// Answers when the test says so, as a language server would.
struct SlowSource final : Source {
    std::vector<std::function<void(Answer)>> open;
    std::vector<Question> asked;
    std::vector<std::string> looked_up;

    void ask(const Question& question, std::function<void(Answer)> answer) override {
        asked.push_back(question);
        open.push_back(std::move(answer));
    }
    void complete_item(const Item& item, std::function<void(Item)> answer) override {
        looked_up.push_back(item.label);
        Item full = item;
        full.about = "All about " + item.label;
        answer(full);
    }
    void reply(std::size_t question, const std::vector<std::string>& labels, bool partial = false) {
        Answer answer;
        answer.partial = partial;
        for (const std::string& label : labels) {
            Item item;
            item.label = label;
            item.kind = ItemKind::function;
            answer.items.push_back(std::move(item));
        }
        open[question](std::move(answer));
    }
};

const syntax::Language& made_up() {
    static const syntax::Language language = [] {
        syntax::Language out;
        out.id = "made-up";
        out.name = "Made up";
        out.keywords = {"while", "with"};
        return out;
    }();
    return language;
}

Question question_at(const std::string& text, text::Position begin, text::Position caret, char trigger = 0) {
    const text::Text whole(text);
    return {"/made/up", &made_up(), whole, caret, whole.slice(whole.offset(begin), whole.offset(caret)), trigger};
}

struct Fixture {
    std::vector<std::shared_ptr<SlowSource>> sources;
    std::shared_ptr<Session> session;
    int changes = 0;

    Fixture(const std::string& text, text::Position begin, text::Position caret, int count = 1) : Fixture(question_at(text, begin, caret), begin, count) {}

    Fixture(Question question, text::Position begin, int count = 1) {
        std::vector<std::shared_ptr<Source>> given;
        for (int i = 0; i < count; ++i) given.push_back(sources.emplace_back(std::make_shared<SlowSource>()));
        session = std::make_shared<Session>(std::move(question), begin, given, [this] { ++changes; });
        session->ask();
    }

    [[nodiscard]] std::vector<std::string> labels() const {
        std::vector<std::string> out;
        for (const Row& row : session->rows()) out.push_back(row.candidate->item.label);
        return out;
    }
};

} // namespace

TEST_CASE("the words of the file are there at once, the server's names when they come") {
    Fixture f("write = 1\nw", {1, 0}, {1, 1});
    CHECK(f.labels() == std::vector<std::string>{"write", "while", "with"});
    CHECK(f.session->waiting());
    f.sources[0]->reply(0, {"walk", "write"});
    CHECK(f.changes == 1);
    CHECK_FALSE(f.session->waiting());
    // "write" is close by and known to the server: once, and first.
    CHECK(f.labels() == std::vector<std::string>{"write", "walk", "while", "with"});
}

TEST_CASE("two servers, one of them late: the rows of the first stay") {
    Fixture f("w", {0, 0}, {0, 1}, 2);
    f.sources[1]->reply(0, {"walk"});
    CHECK(f.session->waiting());
    CHECK(f.labels() == std::vector<std::string>{"walk", "while", "with"});
    f.sources[0]->reply(0, {"wait"});
    CHECK_FALSE(f.session->waiting());
    CHECK(f.labels() == std::vector<std::string>{"wait", "walk", "while", "with"});
}

TEST_CASE("typing narrows without asking again when the server told everything") {
    Fixture f("w", {0, 0}, {0, 1});
    f.sources[0]->reply(0, {"walk", "wait"});
    f.session->typed(text::Text("wal"), {0, 3});
    CHECK(f.labels() == std::vector<std::string>{"walk"});
    CHECK(f.sources[0]->asked.size() == 1);
    f.session->typed(text::Text("w"), {0, 1});
    CHECK(f.labels().size() == 4);
}

TEST_CASE("a server that told only a part is asked again with the new word") {
    Fixture f("w", {0, 0}, {0, 1});
    f.sources[0]->reply(0, {"walk"}, true);
    f.session->typed(text::Text("wo"), {0, 2});
    REQUIRE(f.sources[0]->asked.size() == 2);
    CHECK(f.sources[0]->asked[1].word == "wo");
    CHECK(f.sources[0]->asked[1].at == text::Position{0, 2});
    f.sources[0]->reply(1, {"world"}, true);
    CHECK(f.labels() == std::vector<std::string>{"world"});
}

TEST_CASE("letters typed while the server thinks do not flood it, the last word is asked for") {
    Fixture f("w", {0, 0}, {0, 1});
    f.session->typed(text::Text("wo"), {0, 2});
    f.session->typed(text::Text("wor"), {0, 3});
    CHECK(f.sources[0]->asked.size() == 1);
    f.sources[0]->reply(0, {"walk"}, true);
    REQUIRE(f.sources[0]->asked.size() == 2);
    CHECK(f.sources[0]->asked[1].word == "wor");
}

TEST_CASE("a slow server does not push a word of the file down for what it told about fewer letters") {
    Fixture f("total = 1\nt", {1, 0}, {1, 1});
    f.sources[0]->reply(0, {"totally"}, true); // a hundred names of thousands, "total" was none of them
    CHECK(f.labels() == std::vector<std::string>{"totally", "total"});
    f.session->typed(text::Text("total = 1\nto"), {1, 2});
    CHECK(f.labels().front() == "totally"); // the next answer may be there in a moment
    f.session->stop_waiting();
    CHECK(f.labels().front() == "total");
    f.sources[0]->reply(1, {"totally"}, true);
    CHECK(f.labels().front() == "totally"); // now it did not name it for these letters
}

TEST_CASE("an answer to an old question changes nothing") {
    Fixture f("w", {0, 0}, {0, 1});
    f.sources[0]->reply(0, {"walk"}, true);
    f.session->typed(text::Text("wo"), {0, 2});
    f.sources[0]->reply(1, {"world"});
    f.sources[0]->reply(0, {"worn out"});
    CHECK(f.labels() == std::vector<std::string>{"world"});
}

TEST_CASE("after a dot only the names of that thing are offered once the server knows them") {
    Fixture f("write = 1\nthing.w", {1, 6}, {1, 7});
    CHECK(f.labels() == std::vector<std::string>{"write"}); // better than nothing
    f.sources[0]->reply(0, {"width"});
    CHECK(f.labels() == std::vector<std::string>{"width"});
}

TEST_CASE("right after a dot the list is short: the inner names of a language come with an underscore or by hand") {
    const std::vector<std::string> told = {"cost", "name", "__class__", "__doc__"};
    Fixture f(question_at("item.", {0, 5}, {0, 5}, '.'), {0, 5});
    f.sources[0]->reply(0, told);
    CHECK(f.labels() == std::vector<std::string>{"cost", "name"});
    f.session->typed(text::Text("item.__"), {0, 7});
    CHECK(f.labels() == std::vector<std::string>{"__class__", "__doc__"});
    f.session->typed(text::Text("item.cl"), {0, 7}); // whoever knows the name finds it
    CHECK(f.labels() == std::vector<std::string>{"__class__"});
    f.session->typed(text::Text("item."), {0, 5});
    CHECK(f.labels() == std::vector<std::string>{"cost", "name"});

    Fixture by_hand("item.", {0, 5}, {0, 5}); // Ctrl+Space
    by_hand.sources[0]->reply(0, told);
    CHECK(by_hand.labels() == std::vector<std::string>{"__class__", "__doc__", "cost", "name"});
}

TEST_CASE("a name that would replace the dot too is not better for it") {
    Fixture f("cart.", {0, 5}, {0, 5});
    // What TypeScript says about a list: cart[Symbol].
    Item symbol;
    symbol.label = "Symbol";
    symbol.filter = ".Symbol";
    symbol.insert = "[Symbol]";
    symbol.order = "15";
    symbol.replaces = text::Range{{0, 4}, {0, 5}};
    Answer answer;
    answer.items = {symbol};
    for (const char* label : {"sort", "map", "at"}) {
        answer.items.emplace_back().label = label;
        answer.items.back().order = "11";
    }
    f.sources[0]->open[0](answer);
    CHECK(f.labels() == std::vector<std::string>{"at", "map", "sort", "Symbol"});
    f.session->typed(text::Text("cart.s"), {0, 6});
    CHECK(f.labels() == std::vector<std::string>{"sort", "Symbol"});
    f.session->typed(text::Text("cart.sy"), {0, 7});
    REQUIRE(f.labels() == std::vector<std::string>{"Symbol"});
    CHECK(f.session->replaced_by(f.session->rows().front().candidate->item) == text::Range{{0, 4}, {0, 7}});
}

TEST_CASE("the help text of a row is asked for once") {
    Fixture f("w", {0, 0}, {0, 1});
    f.sources[0]->reply(0, {"walk"});
    int told = 0;
    const std::vector<Row> rows = f.session->rows();
    f.session->ask_about(*rows[0].candidate, [&told] { ++told; });
    f.session->ask_about(*rows[0].candidate, [&told] { ++told; });
    CHECK(told == 1);
    CHECK(f.sources[0]->looked_up == std::vector<std::string>{"walk"});
    CHECK(f.session->rows()[0].candidate->item.about == "All about walk");
    // Our own words have nobody to ask.
    f.session->ask_about(*f.session->rows().back().candidate, [&told] { ++told; });
    CHECK(told == 1);
}

TEST_CASE("an answer that comes after the list is gone does no harm") {
    Fixture f("w", {0, 0}, {0, 1});
    f.session.reset();
    f.sources[0]->reply(0, {"walk"});
    CHECK(f.changes == 0);
}
