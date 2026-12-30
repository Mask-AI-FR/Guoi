// The colours of languages without a parser, told by the signs alone.
#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

using namespace guoi;
using syntax::Kind;
using File = test::OpenFile;

TEST_CASE("without a parser, the way a name is written says what it is") {
    File haxe("haxe", "@:keep class Order {\n  static var MAX_COUNT = 3;\n  function add(item:T) shop.Store.open(new Item(item));\n}\n");
    File fish("fish", "echo Hello $USER\n");
    platform::settle();
    CHECK(haxe.kind(0, "@:keep") == Kind::decorator);
    CHECK(haxe.kind(0, "Order") == Kind::type);
    CHECK(haxe.kind(1, "MAX_COUNT") == Kind::constant);
    CHECK(haxe.kind(2, "add") == Kind::function);
    CHECK(haxe.kind(2, "T)") == Kind::type);
    CHECK(haxe.kind(2, "open") == Kind::function);
    CHECK(haxe.kind(2, "Item(") == Kind::type);
    CHECK(haxe.kind(2, "item)") == Kind::plain);
    CHECK(fish.kind(0, "Hello") == Kind::plain); // in a shell it says nothing
}

TEST_CASE("without a parser, a text can go over several lines") {
    File fsharp("fsharp", "let help = \"\"\"\nopen the shop // now\n\"\"\"\nlet open = 3 (* a\nlet *) let\n");
    platform::settle();
    CHECK(fsharp.kind(0, "\"\"\"") == Kind::string);
    CHECK(fsharp.kind(1, "open") == Kind::string);
    CHECK(fsharp.kind(1, "// now") == Kind::string);
    CHECK(fsharp.kind(3, "let") == Kind::keyword);
    CHECK(fsharp.kind(4, "let *)") == Kind::comment);
    CHECK(fsharp.kind(4, " let") == Kind::plain);
}

TEST_CASE("without a parser, values and \"this\" look as they do with one") {
    File vala("vala", "if (this.open == true) return null;\n");
    File vb("vb", "If Me.Open = TRUE Then Return Nothing\n");
    platform::settle();
    CHECK(vala.kind(0, "true") == Kind::constant);
    CHECK(vala.kind(0, "null") == Kind::constant);
    CHECK(vala.kind(0, "this") == Kind::plain);
    CHECK(vb.kind(0, "TRUE") == Kind::constant);
    CHECK(vb.kind(0, "Nothing") == Kind::constant);
    CHECK(vb.kind(0, "Me") == Kind::plain);
}

TEST_CASE("a sign in front makes a name out of a keyword") {
    File sparql("sparql", "SELECT ?order WHERE { ?order shop:price 3 }\n");
    File puppet("puppet", "define shop::order($require = false, $port = 1.5) { a.include }\n");
    File ada("ada", "for I in 1..9 loop\n");
    platform::settle();
    CHECK(sparql.kind(0, "SELECT") == Kind::keyword);
    CHECK(sparql.kind(0, "order") == Kind::plain);
    CHECK(puppet.kind(0, "define") == Kind::keyword);
    CHECK(puppet.kind(0, "require") == Kind::plain);
    CHECK(puppet.kind(0, "false") == Kind::constant);
    CHECK(puppet.kind(0, "1.5") == Kind::number);
    CHECK(puppet.kind(0, "include") == Kind::plain);
    CHECK(ada.kind(0, "1.") == Kind::number);
    CHECK(ada.kind(0, "..") == Kind::plain);
    CHECK(ada.kind(0, "9") == Kind::number);
}

TEST_CASE("a star is a comment only where a line begins") {
    File cobol("cobol", "      * The price.\n           COMPUTE TOTAL = A * B. *> of all\n");
    platform::settle();
    CHECK(cobol.kind(0, "The") == Kind::comment);
    CHECK(cobol.kind(1, "* B") == Kind::plain);
    CHECK(cobol.kind(1, "of all") == Kind::comment);
}
