// Languages that write things down in a way of their own.
#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

using namespace guoi;
using syntax::Kind;
using File = test::OpenFile;

TEST_CASE("a function of several equations is one piece, with its type above") {
    File haskell("haskell", R"(module Shop where

total :: [Item] -> Int
total [] = 0
total (item : items) = price item + total items

data Item = Item { price :: Int }
)");
    File erlang("erlang", "-module(shop).\n\ntotal([]) -> 0;\ntotal([Item | Items]) ->\n    price(Item) + total(Items).\n\nprice(Item) -> Item.\n");
    File elixir("elixir", "defmodule Shop do\n  def total([]), do: 0\n  def total([item | items]), do: item.price + total(items)\n\n  def price(item) do\n    item\n  end\nend\n");
    File elm("elm", "module Shop exposing (..)\n\n\ntotal : List Int -> Int\ntotal prices =\n    List.sum prices\n");
    platform::settle();
    CHECK(haskell.parts() == "function total 3-5\ntype Item 7-7\n");
    CHECK(erlang.parts() == "function total 3-5\nfunction price 7-7\n");
    CHECK(elixir.parts() == "module Shop 1-8\n  function total 2-3\n  function price 5-7\n");
    CHECK(elm.parts() == "function total 4-6\n");
}

TEST_CASE("the names of values stay plain where a language has a word for all types") {
    File haskell("haskell", "total :: [Item] -> Int\ntotal items = length items\n");
    File luau("luau", "local function add(sum: number, item: Item): number\n    return sum + item.price\nend\n");
    platform::settle();
    CHECK(haskell.kind(0, "Item") == Kind::type);
    CHECK(test::looks_plain(haskell.kind(1, "items")));
    CHECK(luau.kind(0, "Item") == Kind::type);
    CHECK(test::looks_plain(luau.kind(1, "sum")));
}

TEST_CASE("a function whose body stands beside it is one piece with its body") {
    File dart("dart", "class Shop {\n  int total(List<int> prices) {\n    return prices.length;\n  }\n}\n\nvoid main() {\n  print(1);\n}\n");
    platform::settle();
    CHECK(dart.parts() == "type Shop 1-5\n  method total 2-4\nfunction main 7-9\n");
}

TEST_CASE("pages with a script and a style of their own language") {
    File vue("vue", "<template>\n  <p>{{ total }}</p>\n</template>\n<script setup lang=\"ts\">\nconst total: number = 3;\n</script>\n<style scoped>\np { color: red; }\n</style>\n");
    File svelte("svelte", "<script>\n  let total = 3;\n</script>\n<p>{total}</p>\n<style>\n  p { color: #333; }\n</style>\n");
    File php("php", "<h1>Shop</h1>\n<?php\nfunction total(int $a): int {\n    return $a + 1;\n}\n?>\n<p class=\"b\">x</p>\n");
    File markdown("markdown", "# Shop\n\nSome *words*.\n\n```python\ndef total():\n    return 3\n```\n");
    platform::settle();
    CHECK(vue.kind(4, "const") == Kind::keyword);
    CHECK(vue.kind(4, "number") == Kind::type);
    CHECK(vue.kind(7, "color") != Kind::plain);
    CHECK(svelte.kind(1, "let") == Kind::keyword);
    CHECK(svelte.kind(5, "#333") == Kind::number);
    CHECK(php.kind(0, "h1") == Kind::tag);
    CHECK(php.kind(2, "function") == Kind::keyword);
    CHECK(php.kind(6, "class") == Kind::attribute);
    CHECK(php.parts() == "function total 3-5\n");
    CHECK(markdown.kind(0, "Shop") == Kind::heading);
    CHECK(markdown.kind(5, "def") == Kind::keyword);
    CHECK(markdown.kind(6, "3") == Kind::number);
}

TEST_CASE("the closing line stays visible, also where words close a block") {
    File latex("latex", "\\begin{document}\n\\begin{itemize}\n  \\item One\n  \\item Two\n\\end{itemize}\n\\end{document}\n");
    File lua("lua", "function total(a)\n  if a then\n    return 1\n  end\nend\n");
    File make("makefile", "all: shop\n\nshop: main.c\n\tcc -o $@ $<\n\t@echo done\n");
    platform::settle();
    CHECK(latex.folds() == "1-5 2-4");
    CHECK(lua.folds() == "1-4 2-3");
    CHECK(make.folds() == "3-5");
}

TEST_CASE("a tag without an end is one line, not all up to the next tag") {
    File page("html", "<html>\n  <head>\n    <meta charset=\"utf-8\">\n    <link rel=\"icon\">\n\n    <script>\n      run();\n    </script>\n  </head>\n</html>\n");
    platform::settle();
    CHECK(page.folds() == "1-9 2-8 6-7");
}

TEST_CASE("the parts of a config file reach to the next one") {
    File file("conf", "# Starts the shop.\n[Desktop Entry]\nName[fr]=Boutique\nPort 8080\nTerminal=false\n\n[Desktop Action New]\n; old\nExec=shop \\\n  --new\n\n[Empty]\n");
    platform::settle();
    CHECK(file.parts() == "heading Desktop Entry 2-5\nheading Desktop Action New 7-10\nheading Empty 12-12\n");
    CHECK(file.folds() == "2-5 7-10 9-10");
    CHECK(file.kind(1, "Desktop") == Kind::type);
    CHECK(test::looks_plain(file.kind(2, "Name")));
    CHECK(file.kind(2, "Boutique") == Kind::string);
    CHECK(file.kind(3, "8080") == Kind::number);
    CHECK(file.kind(4, "false") == Kind::constant);
    CHECK(file.kind(7, "old") == Kind::comment);
    CHECK(file.kind(9, "--new") == Kind::string);
}

TEST_CASE("a part that is switched off looks like a comment as a whole") {
    File kdl("kdl", "input {\n    /-mouse \"fast\" { speed 3; }\n    touch true\n}\n");
    File clojure("clojure", "(def limit 3)\n#_(println \"old\" 4)\n");
    platform::settle();
    for (const std::string_view word : {"mouse", "\"fast\"", "speed", "3"}) CHECK(kdl.kind(1, word) == Kind::comment);
    CHECK(kdl.kind(2, "true") == Kind::constant);
    CHECK(clojure.kind(0, "3") == Kind::number);
    for (const std::string_view word : {"println", "\"old\"", "4"}) CHECK(clojure.kind(1, word) == Kind::comment);
}

TEST_CASE("Perl: each text behind << ends at its own word, and the manual in the file folds") {
    File file("perl", "=head1 NAME\n\nOrders\n\n=cut\n\nmy $a = <<ONE;\nold\nONE\nmy $b = <<~TWO;\n    new\n    TWO\nmy $c = 3;\n");
    platform::settle();
    CHECK(file.kind(2, "Orders") == Kind::comment);
    CHECK(file.kind(7, "old") == Kind::string);
    CHECK(file.kind(10, "new") == Kind::string);
    CHECK(file.kind(12, "my") == Kind::keyword);
    CHECK(file.kind(12, "3") == Kind::number);
    CHECK(file.folds() == "1-5");
}

TEST_CASE("a name in quotes is listed without them") {
    File meson("meson", "project('bakery', 'cpp')\nexecutable('shop',\n  'main.cpp',\n)\n");
    File nushell("nushell", "def \"shop open\" [name: string] {\n  print $name\n}\n");
    platform::settle();
    CHECK(meson.parts() == "other shop 2-4\n");
    CHECK(nushell.parts() == "function shop open 1-3\n");
    REQUIRE(nushell.colours.symbols().size() == 1);
    CHECK(nushell.colours.symbols()[0].name_range.start.column == 5);
    CHECK(nushell.colours.symbols()[0].name_range.end.column == 14);
}

TEST_CASE("a heading in Typst holds what is below it, and code in the text has the colours of code") {
    File typst("typst", "= Shop\n#let price(n) = n * 2\n\n== Bread <bread>\nFor #price(4) euros.\n\n= Till\nClosed.\n");
    platform::settle();
    CHECK(typst.parts() == "heading Shop 1-6\n  function price 2-2\n  heading Bread 4-6\nheading Till 7-8\n");
    CHECK(typst.kind(0, "Shop") == Kind::heading);
    CHECK(typst.kind(1, "let") == Kind::keyword);
    CHECK(typst.kind(4, "For") == Kind::plain);
    CHECK(typst.kind(4, "price") == Kind::function);
}

TEST_CASE("signs that only separate are quiet in every language, but not inside of something with a colour") {
    struct Sign {
        std::string_view language;
        std::string_view text;
        std::string_view sign;
        Kind kind;
    };
    for (const Sign& sign : {Sign{"python", "total = self.price", ".price", Kind::punctuation}, Sign{"python", "price: int", ":", Kind::punctuation},
                             Sign{"python", "@app.route(\"/\")\ndef x(): ...", ".route", Kind::decorator}, Sign{"typescript", "let id: number;", ":", Kind::punctuation},
                             Sign{"json", "{ \"a\": 1 }", ":", Kind::punctuation}, Sign{"java", "import java.util.List;", ".util", Kind::punctuation},
                             Sign{"kotlin", "val id: Int = 1", ":", Kind::punctuation}, Sign{"python", "x = 'a.b: c'", ".b", Kind::string}}) {
        File file(sign.language, sign.text);
        platform::settle();
        CAPTURE(sign.text);
        CHECK(file.kind(0, sign.sign) == sign.kind);
    }
}

TEST_CASE("words of a statement that is not finished yet have their colour already") {
    struct Half {
        std::string_view language;
        std::string_view text;
        std::string_view word;
    };
    for (const Half& half : {Half{"lua", "local function add(a)\n  if a then", "if"}, Half{"julia", "function total(items", "function"},
                             Half{"makefile", "-include $(B)/a.mk\nifeq (", "ifeq"}, Half{"csharp", "class A {\n  public", "public"},
                             Half{"r", "total <- function(a, b", "function"}, Half{"perl", "sub total {\n  my", "my"},
                             Half{"kotlin", "class A {\n  private", "private"}, Half{"php", "<?php\nclass A {\n  final", "final"}}) {
        File file(half.language, half.text);
        platform::settle();
        CAPTURE(half.language);
        CHECK(file.kind(file.text.line_count() - 1, half.word) == Kind::keyword);
    }
}
