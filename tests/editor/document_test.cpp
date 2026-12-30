#include "editor/document.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <random>
#include <string>

using namespace guoi::editor;
using guoi::text::Text;

TEST_CASE("undo and redo bring back text and cursors") {
    Document document(Text("one two"));
    document.set_cursors({{3, 3}, {7, 7}});
    document.apply({{3, 0, "!"}, {7, 0, "?"}});
    CHECK(document.text().str() == "one! two?");
    CHECK(document.cursors()[1].head == 9);
    CHECK(document.unsaved());
    CHECK(document.undo());
    CHECK(document.text().str() == "one two");
    CHECK(document.cursors()[0].head == 3);
    CHECK_FALSE(document.unsaved());
    CHECK(document.redo());
    CHECK(document.text().str() == "one! two?");
    CHECK_FALSE(document.redo());
}

TEST_CASE("joined edits are one step") {
    Document document;
    document.apply({{0, 0, "a"}});
    document.apply({{1, 0, "b"}}, {}, true);
    document.apply({{2, 0, "c"}}, {}, true);
    CHECK(document.text().str() == "abc");
    CHECK(document.undo());
    CHECK(document.text().str().empty());
    CHECK(document.redo());
    CHECK(document.text().str() == "abc");
}

TEST_CASE("a typed word is taken back as one change, not letter by letter") {
    Document document(Text("one\n"));
    std::vector<guoi::text::Change> heard;
    document.listen([&](const Text&, const auto& changes) { heard = changes; });
    document.apply({{0, 3, "t"}});
    document.apply({{1, 0, "w"}}, {}, true);
    document.apply({{2, 0, "o\n"}}, {}, true);
    document.undo();
    REQUIRE(heard.size() == 1);
    CHECK(heard[0].removed == 4);
    CHECK(heard[0].added == 3);
    CHECK(heard[0].old_end == guoi::text::Position{1, 0});
    CHECK(heard[0].new_end == guoi::text::Position{0, 3});
    // Backspace, again and again.
    document.apply({{2, 1, ""}});
    document.apply({{1, 1, ""}}, {}, true);
    document.undo();
    REQUIRE(heard.size() == 1);
    CHECK(heard[0].at == 1);
    CHECK(heard[0].added == 2);
    CHECK(heard[0].new_end == guoi::text::Position{0, 3});
    CHECK(document.text().str() == "one\n");
}

TEST_CASE("listeners hear every change in order") {
    Document document(Text("abc"));
    std::vector<guoi::text::Change> heard;
    const int id = document.listen([&](const Text&, const auto& changes) { heard.insert(heard.end(), changes.begin(), changes.end()); });
    document.apply({{0, 1, ""}, {2, 1, "XY"}});
    REQUIRE(heard.size() == 2);
    CHECK(heard[0].at == 2);
    CHECK(heard[1].at == 0);
    document.forget(id);
    document.undo();
    CHECK(heard.size() == 2);
    CHECK(document.text().str() == "abc");
}

TEST_CASE("cursors that meet become one") {
    Document document(Text("abcdefgh"));
    document.set_cursors({{6, 6}, {1, 3}, {2, 5}, {6, 6}, {99, 99}});
    REQUIRE(document.cursors().size() == 3);
    CHECK(document.cursors()[0].from() == 1);
    CHECK(document.cursors()[0].to() == 5);
    CHECK(document.cursors()[2].head == 8);
}

TEST_CASE("a file counts as saved again after undoing back to what was saved") {
    Document document(Text("a"));
    document.apply({{1, 0, "b"}});
    document.mark_saved();
    CHECK_FALSE(document.unsaved());
    document.apply({{2, 0, "c"}}, {}, true); // the same word goes on
    CHECK(document.unsaved());
    document.undo();
    CHECK(document.text().str() == "ab"); // undo stops at what is on disk
    CHECK_FALSE(document.unsaved());
    document.undo();
    CHECK(document.unsaved());
    document.redo();
    CHECK_FALSE(document.unsaved());
}

TEST_CASE("a file that changed on disk keeps the caret in its line") {
    Document document(Text("one\ntwo\nthree\nfour"));
    document.set_cursors({{9, 9}}); // the h of three
    std::vector<guoi::text::Change> heard;
    document.listen([&](const Text&, const auto& changes) { heard = changes; });
    document.replace_all(Text("one\nTWO\nand\nthree\nfour"));
    CHECK(document.text().position(document.cursors()[0].head) == guoi::text::Position{3, 1});
    REQUIRE(heard.size() == 1);
    CHECK(heard[0].removed < 5); // only what is different
    CHECK_FALSE(document.unsaved());
    document.undo();
    CHECK(document.text().str() == "one\ntwo\nthree\nfour");
    CHECK(document.unsaved());
    document.replace_all(Text("caf\u00e9"));
    document.replace_all(Text("caf\u00e8")); // never cuts a letter in two
    CHECK(document.text().str() == "caf\u00e8");
}

TEST_CASE("the history forgets its oldest steps when it gets too big") {
    Document document;
    document.limit_history(50000);
    for (int i = 0; i < 100; ++i) document.apply({{0, 0, std::string(1000, 'x')}});
    int steps = 0;
    while (document.undo()) ++steps;
    CHECK(steps > 5);
    CHECK(steps < 20);
    CHECK(document.unsaved());
    CHECK(document.text().size() == static_cast<std::size_t>(100 - steps) * 1000);
}

TEST_CASE("thousands of edits at once are one step and one change") {
    std::string plain;
    for (int i = 0; i < 3000; ++i) plain += "word and ";
    Document document{Text(plain)};
    document.set_cursors({{9, 9}});
    std::size_t heard = 0;
    document.listen([&](const Text&, const auto& changes) { heard += changes.size(); });
    std::vector<guoi::text::Edit> edits;
    for (std::size_t i = 0; i < 3000; ++i) edits.push_back({i * 9, 4, "thing"});
    document.apply(edits);
    CHECK(heard == 1);
    CHECK(document.text().slice(0, 20) == "thing and thing and ");
    CHECK(document.cursors()[0].head == 10);
    document.undo();
    CHECK(document.text().str() == plain);
}

TEST_CASE("what was worked out for an older text is not put in") {
    Document document(Text("one two"));
    document.set_cursors({{7, 7}});
    const Edited late = edited(document.text(), {{0, 3, "a"}, {4, 3, "bcd"}});
    document.apply({{0, 0, "x"}});
    CHECK_FALSE(document.apply(late));
    CHECK(document.text().str() == "xone two");
    document.undo();
    CHECK(document.apply(late)); // it is the same text again
    CHECK(document.text().str() == "a bcd");
    CHECK(document.cursors()[0].head == 5);
    document.undo();
    CHECK(document.text().str() == "one two");
}

TEST_CASE("the difference of two texts is found, and nothing else changes") {
    std::mt19937 random(8);
    const std::vector<std::string> signs = {"a", "b", "\n", "é", "è", "日", "👍", "x"};
    const auto some = [&](int count) {
        std::string out;
        for (int i = 0; i < count; ++i) out += signs[random() % signs.size()];
        return out;
    };
    for (int round = 0; round < 300; ++round) {
        // Long enough for several blocks of the text now and then.
        const std::string start = some(static_cast<int>(random() % (round % 10 == 0 ? 9000 : 5)));
        const std::string end = some(static_cast<int>(random() % (round % 9 == 0 ? 9000 : 5)));
        const Text before(start + some(static_cast<int>(random() % 4)) + end);
        const Text after(start + some(static_cast<int>(random() % 4)) + end);
        const Edited way = difference(before, after);
        REQUIRE(way.after.str() == after.str());
        if (before.str() == after.str()) {
            CHECK(way.changes.empty());
            continue;
        }
        REQUIRE(way.changes.size() == 1);
        const guoi::text::Change& change = way.changes[0];
        CHECK(change.at >= start.size() - std::min<std::size_t>(start.size(), 3)); // a letter is never cut in two
        CHECK(change.removed <= 16);
        CHECK(before.slice(0, change.at) + after.slice(change.at, change.at + change.added) + before.slice(change.at + change.removed, before.size()) == after.str());
        CHECK(change.start == after.position(change.at));
        CHECK(change.old_end == before.position(change.at + change.removed));
        CHECK(change.new_end == after.position(change.at + change.added));
    }
}

TEST_CASE("random edits on several cursors: undo all, redo all") {
    std::mt19937 random(5);
    std::string plain = "start\nof \u00e9 text\n";
    Document document{Text(plain)};
    std::vector<std::string> states = {plain};
    for (int i = 0; i < 1200; ++i) {
        std::vector<guoi::text::Edit> edits;
        for (int n = 0; n < 1 + i % 4; ++n) {
            edits.push_back({random() % (plain.size() + 1), random() % 4, i % 5 == 0 ? "\n" : std::string(random() % 3, char('a' + i % 26))});
        }
        // The same thing on a plain string, from the end to the start.
        std::stable_sort(edits.begin(), edits.end(), [](const auto& a, const auto& b) { return a.at < b.at; });
        for (std::size_t n = 0; n + 1 < edits.size(); ++n) edits[n].removed = std::min(edits[n].removed, edits[n + 1].at - edits[n].at);
        for (auto edit = edits.rbegin(); edit != edits.rend(); ++edit) plain.replace(edit->at, std::min(edit->removed, plain.size() - edit->at), edit->inserted);
        const auto before = document.version();
        document.apply(edits);
        if (document.version() != before) states.push_back(plain);
        REQUIRE(document.text().str() == plain);
    }
    for (std::size_t at = states.size() - 1; at > 0; --at) {
        REQUIRE(document.undo());
        REQUIRE(document.text().str() == states[at - 1]);
    }
    CHECK_FALSE(document.undo());
    for (std::size_t at = 1; at < states.size(); ++at) {
        REQUIRE(document.redo());
        REQUIRE(document.text().str() == states[at]);
    }
    CHECK_FALSE(document.redo());
}

TEST_CASE("who listens sees the document as it is after the change") {
    Document document(Text("one"));
    std::vector<bool> unsaved;
    document.listen([&](const Text&, const auto&) { unsaved.push_back(document.unsaved()); });
    document.apply({{3, 0, "!"}});
    CHECK(document.undo());
    CHECK(document.redo());
    document.replace_all(Text("from disk"));
    CHECK(unsaved == std::vector<bool>{true, false, true, false});
}
