#include "complete/completer.hpp"

#include "platform/tasks.hpp"

#include <doctest/doctest.h>

#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace guoi;
using namespace guoi::complete;

namespace {

// A server that knows a few names and answers at once.
struct KnownNames final : Source {
    std::vector<Item> items;
    std::vector<Question> asked;
    std::function<void(Item)> later; // set by a question about one name when `slow`
    bool slow = false;
    void ask(const Question& question, std::function<void(Answer)> answer) override {
        asked.push_back(question);
        answer({items, false});
    }
    void complete_item(const Item& item, std::function<void(Item)> answer) override {
        if (slow) later = std::move(answer);
        else answer(item);
    }
    [[nodiscard]] std::string triggers(const syntax::Language&) const override { return ". "; }
};

// A server that answers when the test says so, and has more to tell after each letter.
struct Thinker final : Source {
    std::function<void(Answer)> waiting;
    void ask(const Question&, std::function<void(Answer)> answer) override { waiting = std::move(answer); }
    void complete_item(const Item& item, std::function<void(Item)> answer) override { answer(item); }
    [[nodiscard]] std::string triggers(const syntax::Language&) const override { return {}; }
    void tell(std::initializer_list<const char*> labels) {
        Answer answer;
        answer.partial = true;
        for (const char* label : labels) answer.items.emplace_back().label = label;
        std::exchange(waiting, {})(std::move(answer));
    }
};

syntax::Language language_with(const std::string& id) {
    syntax::Language out;
    out.id = id;
    out.name = "Made up";
    out.keywords = {"while", "with"};
    return out;
}

// Somebody who types into a file with the list attached to it.
struct Typist {
    syntax::Language language;
    editor::Document document;
    syntax::Syntax syntax;
    editor::View view;
    std::shared_ptr<KnownNames> server = std::make_shared<KnownNames>();
    Completer completer;

    explicit Typist(const std::string& text = {}, const std::string& id = "made-up")
        : language(language_with(id)), document(text::Text(text)), syntax(language, [] {}), view("typist", document, syntax),
          completer(view, document, language, "/made/up.txt") {
        syntax.reset(document.text());
        completer.add(server);
        to_end();
    }
    void to_end() { document.set_cursors({editor::Cursor{document.text().size(), document.text().size()}}); }

    void type(std::string_view letters) {
        for (const char letter : letters) {
            type_quickly(letter);
            platform::settle();
        }
    }
    // The next letter comes before any time has passed.
    void type_quickly(char letter) {
        std::vector<text::Edit> edits;
        for (const editor::Cursor& cursor : document.cursors()) edits.push_back({cursor.from(), cursor.to() - cursor.from(), std::string(1, letter)});
        document.apply(std::move(edits));
        completer.on_typed(std::string_view(&letter, 1));
        completer.on_moved();
    }
    void backspace() {
        const std::size_t at = document.cursors().back().head;
        document.apply({{at - 1, 1, {}}});
        completer.on_moved();
        platform::settle();
    }
    void click(text::Position at) {
        view.select({at, at});
        completer.on_moved();
        platform::settle();
    }
    bool key(int key, int mods = 0) {
        const bool taken = completer.before_key(key, mods);
        platform::settle();
        return taken;
    }
    void offer(const std::string& label, const std::string& insert = {}) {
        Item item;
        item.label = label;
        item.insert = insert;
        item.snippet = !insert.empty();
        item.kind = ItemKind::function;
        server->items.push_back(std::move(item));
    }
    [[nodiscard]] std::string text() const { return document.text().slice(0, document.text().size()); }
};

} // namespace

TEST_CASE("the list opens with the first letter of a word and closes with its last") {
    Typist typist;
    CHECK_FALSE(typist.completer.is_open());
    typist.type("w");
    CHECK(typist.completer.is_open());
    typist.type("hil");
    CHECK(typist.completer.is_open());
    typist.type("e");
    CHECK_FALSE(typist.completer.is_open()); // nothing more to offer than what is there
    typist.type(" ");
    CHECK_FALSE(typist.completer.is_open());
}

TEST_CASE("no key is taken while nothing is shown") {
    Typist typist;
    for (const int key : {keys::kTab, keys::kEnter, keys::kUp, keys::kDown, keys::kEscape, keys::kPageDown}) CHECK_FALSE(typist.key(key));
    typist.type("zq");
    CHECK_FALSE(typist.completer.is_open());
    CHECK_FALSE(typist.key(keys::kTab));
}

TEST_CASE("arrows, Tab, Enter and Escape belong to the open list, other keys and shortcuts do not") {
    Typist typist;
    typist.type("w");
    CHECK(typist.key(keys::kDown));
    CHECK(typist.key(keys::kUp));
    CHECK(typist.key(keys::kPageDown));
    CHECK_FALSE(typist.key(keys::kLeft));
    CHECK_FALSE(typist.key('A'));
    CHECK_FALSE(typist.key(keys::kDown, keys::kShift));
    CHECK_FALSE(typist.key(keys::kTab, keys::kShift));
    CHECK(typist.completer.is_open());
    CHECK(typist.key(keys::kTab));
    CHECK_FALSE(typist.completer.is_open());
}

TEST_CASE("Escape closes the list for this word, the next word opens it again") {
    Typist typist;
    typist.type("wh");
    CHECK(typist.key(keys::kEscape));
    CHECK_FALSE(typist.completer.is_open());
    CHECK_FALSE(typist.key(keys::kEscape));
    typist.type("i");
    CHECK_FALSE(typist.completer.is_open());
    typist.type(" w");
    CHECK(typist.completer.is_open());
}

TEST_CASE("Backspace makes the list wide again, and closes it with the first letter") {
    Typist typist("a ");
    typist.type("wit");
    typist.backspace();
    CHECK(typist.completer.is_open());
    typist.backspace();
    typist.backspace();
    CHECK_FALSE(typist.completer.is_open());
}

TEST_CASE("moving the caret away closes the list") {
    Typist typist("one\n");
    typist.type("w");
    typist.click({0, 1});
    CHECK_FALSE(typist.completer.is_open());
    // Moving alone opens nothing.
    typist.click({1, 1});
    CHECK_FALSE(typist.completer.is_open());
}

TEST_CASE("Enter after a word that is complete makes a new line, unless a row was chosen") {
    Typist typist;
    typist.offer("print");
    typist.offer("printf");
    typist.type("print");
    REQUIRE(typist.completer.is_open()); // "printf" is still there to choose
    CHECK_FALSE(typist.key(keys::kEnter));
    CHECK_FALSE(typist.completer.is_open());
    typist.type(" print");
    CHECK(typist.key(keys::kDown));
    CHECK(typist.key(keys::kEnter));
}

TEST_CASE("Enter takes the choice while the word is not complete") {
    Typist typist;
    typist.offer("print");
    typist.type("pri");
    CHECK(typist.key(keys::kEnter));
    CHECK_FALSE(typist.completer.is_open());
}

TEST_CASE("a sign of the server opens the list, a space never does") {
    Typist typist("thing");
    typist.offer("cost");
    typist.type(" ");
    CHECK_FALSE(typist.completer.is_open());
    typist.backspace();
    typist.type(".");
    CHECK(typist.completer.is_open());
    REQUIRE_FALSE(typist.server->asked.empty());
    CHECK(typist.server->asked.back().trigger == '.');
    // A letter and Backspace: still after the dot, so still open.
    typist.type("c");
    typist.backspace();
    CHECK(typist.completer.is_open());
    typist.backspace();
    CHECK_FALSE(typist.completer.is_open());
}

TEST_CASE("numbers and running text open nothing, Ctrl+Space does") {
    Typist code;
    code.type("0w");
    CHECK_FALSE(code.completer.is_open());

    Typist text("wonder ", "markdown");
    text.type("wo");
    CHECK_FALSE(text.completer.is_open());
    CHECK(text.key(' ', keys::kCtrl));
    CHECK(text.completer.is_open());
}

TEST_CASE("turned off, only Ctrl+Space opens the list") {
    Typist typist;
    typist.completer.set_automatic(false);
    typist.type("w");
    CHECK_FALSE(typist.completer.is_open());
    typist.completer.open();
    platform::settle();
    CHECK(typist.completer.is_open());
}

TEST_CASE("Ctrl+Space where nothing fits says so and leaves the keys alone") {
    Typist typist("zzz");
    typist.key(' ', keys::kCtrl);
    CHECK(typist.completer.is_open());
    CHECK_FALSE(typist.key(keys::kTab));
    CHECK_FALSE(typist.key(keys::kEnter));
    CHECK(typist.key(keys::kEscape));
    CHECK_FALSE(typist.completer.is_open());
}

TEST_CASE("a suggestion goes to every cursor") {
    Typist typist("co = 1\nco = 2\nco");
    typist.offer("cost");
    typist.document.set_cursors({editor::Cursor{2, 2}, editor::Cursor{9, 9}, editor::Cursor{16, 16}});
    typist.type("s");
    REQUIRE(typist.completer.is_open());
    CHECK(typist.key(keys::kTab));
    CHECK(typist.text() == "cost = 1\ncost = 2\ncost");
    CHECK(typist.document.cursors().size() == 3);
    typist.document.undo();
    CHECK(typist.text() == "cos = 1\ncos = 2\ncos");
}

TEST_CASE("an import that comes after the suggestion is still added, above it only") {
    for (const int line : {0, 3}) {
        Typist typist("import a\n\n\n");
        typist.offer("price");
        typist.server->slow = true;
        typist.type("pri");
        REQUIRE(typist.key(keys::kTab));
        REQUIRE(typist.text() == "import a\n\n\nprice");
        REQUIRE(typist.server->later);
        Item full;
        full.label = "price";
        full.also = {{text::Range{{line, 0}, {line, 0}}, "import b\n"}};
        typist.server->later(full);
        platform::settle();
        CHECK(typist.text() == (line == 0 ? "import b\nimport a\n\n\nprice" : "import a\n\n\nprice"));
        const std::size_t end = typist.document.text().size();
        CHECK(typist.document.cursors().back().head == end); // the caret stays after the word
    }
}

TEST_CASE("a word of the text is not offered for itself, and Enter after it still makes a new line") {
    Typist typist("order = orders\n");
    typist.type("order");
    REQUIRE(typist.completer.is_open()); // for "orders"
    CHECK_FALSE(typist.key(keys::kEnter));
    CHECK_FALSE(typist.completer.is_open());
    typist.type(" + order");
    REQUIRE(typist.key(keys::kTab));
    CHECK(typist.text() == "order = orders\norder + orders");
}

TEST_CASE("a quick second letter: one server answers, the other still thinks, and every row is there") {
    Typist typist;
    const auto quick = std::make_shared<Thinker>();
    const auto slow = std::make_shared<Thinker>();
    typist.completer.add(quick);
    typist.completer.add(slow);
    typist.type_quickly('w');
    quick->tell({"walk", "whale"});
    slow->tell({"wind"});
    REQUIRE(typist.completer.is_open());
    typist.type_quickly('h');
    quick->tell({"whale"});
    REQUIRE(slow->waiting);
    CHECK(typist.key(keys::kTab));
    CHECK(typist.text() == "whale");
}
