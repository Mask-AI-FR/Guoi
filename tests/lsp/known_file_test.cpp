#include "lsp/known_file.hpp"

#include "editor/document.hpp"

#include <doctest/doctest.h>

#include <random>
#include <string>

using namespace guoi;
using namespace guoi::lsp;

namespace {

// What a server does with the changes it is sent.
text::Text served(text::Text text, const json::Value& changes, Units units) {
    for (const json::Value& change : changes.items()) {
        if (!change.has("range")) {
            text = text::Text(change["text"].as_string());
            continue;
        }
        Places places(text, units);
        const text::Range range = places.read_range(change["range"]);
        const std::size_t from = text.offset(range.start);
        text = text.replace(from, text.offset(range.end) - from, change["text"].as_string());
    }
    return text;
}

// Follows a document the way a server follows the editor.
struct Follower {
    editor::Document document;
    text::Text before;
    text::Text server_text;
    Units units;
    int whole_texts = 0;

    Follower(const std::string& text, Units counted) : document(text::Text(text)), before(document.text()), server_text(before), units(counted) {
        document.listen([this](const text::Text& now, const std::vector<text::Change>& changes) {
            const json::Value sent = small_edits(before, now, changes, units);
            for (const json::Value& change : sent.items()) whole_texts += change.has("range") ? 0 : 1;
            server_text = served(server_text, sent, units);
            before = now;
        });
    }
    [[nodiscard]] bool same() const { return server_text.str() == document.text().str(); }
};

} // namespace

TEST_CASE("a server follows typing, several cursors and undo with small edits only") {
    for (const Units units : {Units::utf16, Units::bytes}) {
        Follower f("é one\n𝄞 two\nthree\n", units);
        f.document.apply({{3, 3, "1"}});
        CHECK(f.same());
        f.document.apply({{0, 0, "a"}, {9, 0, "b"}, {15, 1, "ccc"}});
        CHECK(f.same());
        f.document.apply({{0, 1, ""}, {4, 0, "x\ny"}, {12, 3, "z"}});
        CHECK(f.same());
        f.document.undo();
        CHECK(f.same());
        f.document.undo();
        f.document.redo();
        CHECK(f.same());
        CHECK(f.whole_texts == 0);
    }
}

TEST_CASE("a server never loses the thread, whatever is edited") {
    std::mt19937 random(7);
    const std::vector<std::string> words = {"", "a", "é", "\n", "𝄞\n", "two words", "\n\n"};
    Follower f("start\nof it\n", Units::utf16);
    for (int round = 0; round < 400; ++round) {
        std::vector<text::Edit> edits;
        std::size_t at = 0;
        const std::size_t size = f.document.text().size();
        while (edits.size() < 5 && at < size) {
            at += random() % (size + 1);
            if (at > size) break;
            // Only whole characters can be selected in the editor.
            const std::size_t from = f.document.text().offset(f.document.text().position(at));
            const std::string rest = f.document.text().slice(from, std::min(size, from + 8));
            if (!rest.empty() && (static_cast<unsigned char>(rest[0]) & 0xC0) == 0x80) continue;
            const std::size_t removed = !rest.empty() && static_cast<unsigned char>(rest[0]) < 0x80 ? random() % 2 : 0;
            edits.push_back({from, removed, words[random() % words.size()]});
            at = from + removed + 1;
        }
        if (edits.empty()) continue;
        f.document.apply(edits);
        REQUIRE(f.same());
    }
}

TEST_CASE("a hundred changes at once are sent as one new text") {
    Follower f(std::string(400, 'x'), Units::utf16);
    std::vector<text::Edit> edits;
    for (std::size_t i = 0; i < 150; ++i) edits.push_back({i * 2, 1, "yy"});
    f.document.apply(edits);
    CHECK(f.same());
    CHECK(f.whole_texts == 1);
}

TEST_CASE("a server that wants whole texts gets one when it is needed, not at every letter") {
    Abilities abilities;
    abilities.sync = Abilities::Sync::whole_text;
    KnownFile file("/a.py", "python", text::Text("a"));
    CHECK_FALSE(file.waiting().has_value());
    CHECK_FALSE(file.change(text::Text("ab"), {}, abilities).has_value());
    CHECK_FALSE(file.change(text::Text("abc"), {}, abilities).has_value());
    const auto sent = file.waiting();
    REQUIRE(sent.has_value());
    CHECK((*sent)["contentChanges"].items().front()["text"].as_string() == "abc");
    CHECK((*sent)["textDocument"]["version"].as_int() == 3);
    CHECK_FALSE(file.waiting().has_value());
}

TEST_CASE("a problem found before somebody typed is shown at its words, not where they were") {
    Abilities abilities;
    abilities.sync = Abilities::Sync::small_edits;
    const text::Text first("one\nwrong\n");
    KnownFile file("/a.py", "python", first);
    const auto [second, above] = first.apply({0, 0, "new line\n"});
    (void)file.change(second, {above}, abilities);
    const auto [third, before] = second.apply({second.offset({2, 0}), 0, "x "});
    (void)file.change(third, {before}, abilities);
    CHECK(moved({{1, 0}, {1, 5}}, file.past(1), file.text()) == text::Range{{2, 2}, {2, 7}});
    CHECK(moved({{2, 0}, {2, 5}}, file.past(2), file.text()) == text::Range{{2, 2}, {2, 7}});
    CHECK(moved({{2, 2}, {2, 7}}, file.past(3), file.text()) == text::Range{{2, 2}, {2, 7}});
    CHECK(moved({{2, 2}, {2, 7}}, file.past(std::nullopt), file.text()) == text::Range{{2, 2}, {2, 7}});
}
