// The colours of languages without a parser, told by the signs alone.
#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

using namespace guoi;
using syntax::Kind;
using File = test::OpenFile;

TEST_CASE("without a parser, the way a name is written says what it is") {
    File haxe("haxe", "@:keep class Order {\n  static var MAX_COUNT = 3;\n  function add(item:T) shop.Store.open(new Item(item));\n}\n");
    File bat("bat", "start Hello %USER%\n");
    platform::settle();
    CHECK(haxe.kind(0, "@:keep") == Kind::decorator);
    CHECK(haxe.kind(0, "Order") == Kind::type);
    CHECK(haxe.kind(1, "MAX_COUNT") == Kind::constant);
    CHECK(haxe.kind(2, "add") == Kind::function);
    CHECK(haxe.kind(2, "T)") == Kind::type);
    CHECK(haxe.kind(2, "open") == Kind::function);
    CHECK(haxe.kind(2, "Item(") == Kind::type);
    CHECK(haxe.kind(2, "item)") == Kind::plain);
    CHECK(bat.kind(0, "Hello") == Kind::plain); // in a shell it says nothing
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

TEST_CASE("without a parser, a type that everybody has looks like every other type") {
    File vala("vala", "int count = 1;\nvar text = order.string;\nJSON::Item one;\nstring name(bool is_open) {\n");
    File vb("vb", "Dim count As Integer\n");
    platform::settle();
    CHECK(vala.kind(0, "int") == Kind::type);
    CHECK(vala.kind(1, "string") == Kind::plain);
    CHECK(vala.kind(2, "JSON") == Kind::type);
    CHECK(vala.kind(3, "string") == Kind::type);
    CHECK(vala.kind(3, "bool") == Kind::type);
    CHECK(vb.kind(0, "Integer") == Kind::type);
}

TEST_CASE("without a parser, a word that holds others is a type like them") {
    File thrift("thrift", "struct Order {\n  1: list<Item> items\n  2: string name\n}\n");
    platform::settle();
    CHECK(thrift.kind(0, "struct") == Kind::keyword);
    CHECK(thrift.kind(1, "list") == Kind::type);
    CHECK(thrift.kind(1, "Item") == Kind::type);
    CHECK(thrift.kind(2, "string") == Kind::type);
}

TEST_CASE("without a parser, the part of a thing is no type") {
    File fsharp("fsharp", "let price = item.Price + items[0].Tax\nlet empty = List.Empty\nlet limit = order.LIMIT\n");
    platform::settle();
    CHECK(fsharp.kind(0, "Price") == Kind::plain);
    CHECK(fsharp.kind(0, "Tax") == Kind::plain);
    CHECK(fsharp.kind(1, "List") == Kind::type);
    CHECK(fsharp.kind(1, "Empty") == Kind::type);
    CHECK(fsharp.kind(2, "LIMIT") == Kind::constant);
}

TEST_CASE("without a parser, the name of a field is no type") {
    File fsharp("fsharp", "type Order = { Price: int; Name: string }\n");
    File mojo("mojo", "except Error:\n");
    platform::settle();
    CHECK(fsharp.kind(0, "Order") == Kind::type);
    CHECK(fsharp.kind(0, "Price") == Kind::plain);
    CHECK(fsharp.kind(0, "Name") == Kind::plain);
    CHECK(mojo.kind(0, "Error") == Kind::type);
}

TEST_CASE("words for people have no colour until the next command begins") {
    File bat("bat", "echo ERROR: the path is set in C:\\shop & exit /b 1\n");
    File drawing("plantuml", "Anna -> Shop : start the note\nnote right\n");
    File plan("d2", "till: the label of it is true\n");
    File story("cucumber", "@fast @slow\nGiven a shop and \"bread\"\n");
    platform::settle();
    CHECK(bat.kind(0, "echo") == Kind::keyword);
    CHECK(bat.kind(0, "set") == Kind::plain);
    CHECK(bat.kind(0, "in ") == Kind::plain);
    CHECK(bat.kind(0, "exit") == Kind::keyword);
    CHECK(drawing.kind(0, "start") == Kind::plain);
    CHECK(plan.kind(0, "label") == Kind::plain);
    CHECK(plan.kind(0, "true") == Kind::constant);
    CHECK(drawing.kind(1, "note") == Kind::keyword);
    CHECK(story.kind(0, "@slow") == Kind::decorator);
    CHECK(story.kind(1, "Given") == Kind::keyword);
    CHECK(story.kind(1, "and") == Kind::plain);
    CHECK(story.kind(1, "\"bread\"") == Kind::string);
}

TEST_CASE("a style sheet without a parser has the colours of one with it") {
    File sheet("sass", ".shop.open > #cart\n  color: #336699\n  width: 10% + .5em\n");
    platform::settle();
    CHECK(sheet.kind(0, "shop") == Kind::attribute);
    CHECK(sheet.kind(0, "open") == Kind::attribute);
    CHECK(sheet.kind(0, "cart") == Kind::attribute);
    CHECK(sheet.kind(1, "color") == Kind::plain);
    CHECK(sheet.kind(1, "#336699") == Kind::number);
    CHECK(sheet.kind(2, "%") == Kind::number);
    CHECK(sheet.kind(2, ".5em") == Kind::number);
}

TEST_CASE("a sign in front makes a name out of a keyword") {
    File sparql("sparql", "SELECT ?order WHERE { ?order shop:price 3 }\n");
    File puppet("puppet", "define shop::order($require = false, $port = 1.5) { a.include }\n");
    File ada("ada", "for I in 1..9 loop\n");
    File cypher("cypher", "MATCH (o:Order) RETURN o ORDER BY o\n");
    platform::settle();
    CHECK(sparql.kind(0, "SELECT") == Kind::keyword);
    CHECK(sparql.kind(0, "order") == Kind::plain);
    CHECK(puppet.kind(0, "define") == Kind::keyword);
    CHECK(puppet.kind(0, "require") == Kind::plain);
    CHECK(puppet.kind(0, "false") == Kind::constant);
    CHECK(puppet.kind(0, "1.5") == Kind::number);
    CHECK(puppet.kind(0, "include") == Kind::plain);
    CHECK(cypher.kind(0, "Order)") == Kind::plain);
    CHECK(cypher.kind(0, "ORDER") == Kind::keyword);
    CHECK(ada.kind(0, "1.") == Kind::number);
    CHECK(ada.kind(0, "..") == Kind::plain);
    CHECK(ada.kind(0, "9") == Kind::number);
}

TEST_CASE("a keyword that gets a value is a name") {
    File bat("bat", "set dir=C:\\shop\n");
    File vala("vala", "make (default=3, is_open == default);\n");
    platform::settle();
    CHECK(bat.kind(0, "set") == Kind::keyword);
    CHECK(bat.kind(0, "dir") == Kind::plain);
    CHECK(vala.kind(0, "default=") == Kind::plain);
    CHECK(vala.kind(0, "default)") == Kind::keyword);
}

TEST_CASE("a star is a comment only where a line begins") {
    File cobol("cobol", "      * The price.\n           COMPUTE TOTAL = A * B. *> of all\n");
    platform::settle();
    CHECK(cobol.kind(0, "The") == Kind::comment);
    CHECK(cobol.kind(1, "* B") == Kind::plain);
    CHECK(cobol.kind(1, "of all") == Kind::comment);
}

TEST_CASE("in settings, the first word of a line is what it sets") {
    File nginx("nginx", "server {\n  listen 80; root /srv/server;\n  gzip on; # no\n  location /a { return 404; }\n}\n");
    File apache("apacheconf", "<Directory /srv/Listen>\n  RewriteEngine Off\n</Directory>\n");
    File caddy("caddyfile", "shop.example.org {\n\treverse_proxy orders:80 {\n\t\theader_up X-Real-IP {remote_host}\n\t}\n}\n");
    platform::settle();
    CHECK(nginx.kind(0, "server") == Kind::keyword);
    CHECK(nginx.kind(1, "listen") == Kind::keyword);
    CHECK(nginx.kind(1, "80") == Kind::number);
    CHECK(nginx.kind(1, "root") == Kind::keyword);
    CHECK(nginx.kind(1, "srv") == Kind::plain);
    CHECK(nginx.kind(2, "on") == Kind::constant);
    CHECK(nginx.kind(2, "no") == Kind::comment);
    CHECK(nginx.kind(3, "return") == Kind::keyword);
    CHECK(apache.kind(0, "Directory") == Kind::keyword);
    CHECK(apache.kind(1, "Off") == Kind::constant);
    CHECK(apache.kind(2, "Directory") == Kind::keyword);
    CHECK(caddy.kind(0, "shop") == Kind::plain);
    CHECK(caddy.kind(1, "reverse_proxy") == Kind::keyword);
    CHECK(caddy.kind(2, "remote_host") == Kind::plain);
}

TEST_CASE("in settings, an address or a path is one value") {
    File nginx("nginx", "proxy_pass http://server:8000;\nserver_name server.example.org on.example.org;\ninclude /srv/http/10-shop.conf;\nallow 192.0.2.0/24;\nerror_page 404 /404.html;\n");
    platform::settle();
    CHECK(nginx.kind(0, "http") == Kind::plain);
    CHECK(nginx.kind(0, "server") == Kind::plain);
    CHECK(nginx.kind(0, "8000") == Kind::number);
    CHECK(nginx.kind(1, "server.example") == Kind::plain);
    CHECK(nginx.kind(1, "on.example") == Kind::plain);
    CHECK(nginx.kind(2, "http") == Kind::plain);
    CHECK(nginx.kind(2, "10-shop") == Kind::plain);
    CHECK(nginx.kind(3, "24") == Kind::number);
    CHECK(nginx.kind(4, "404 ") == Kind::number);
    CHECK(nginx.kind(4, "404.html") == Kind::plain);
}
