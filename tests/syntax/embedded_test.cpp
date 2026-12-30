#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

#include <array>
#include <utility>

using namespace guoi;
using syntax::Kind;
using File = test::OpenFile;

TEST_CASE("a script and a style in a page have their own colours") {
    File file("html", R"(<style>
  .shop { color: #333; }
</style>
<p class="a">if this is 1 it stays plain</p>
<script>
  const price = 3; // in cents
</script>
)");
    platform::settle();
    CHECK(file.kind(1, "shop") == Kind::type);
    CHECK(file.kind(1, "#333") == Kind::number);
    CHECK(file.kind(3, "class") == Kind::attribute);
    CHECK(file.kind(3, "if") == Kind::plain);
    CHECK(file.kind(5, "const") == Kind::keyword);
    CHECK(file.kind(5, "3") == Kind::number);
    CHECK(file.kind(5, "// in") == Kind::comment);
    // The page takes over again when the script ends earlier.
    file.edit(file.text.offset(file.find("const")), 0, "</script>");
    platform::settle();
    CHECK(file.kind(5, "const") == Kind::plain);
}

TEST_CASE("typing in a big script changes only what it should") {
    std::string page = "<h1>Shop</h1>\n<script>\n";
    for (int i = 0; i < 400; ++i) page += "const a" + std::to_string(i) + " = 'text';\n";
    File file("html", page + "</script>\n<b>end</b>\n");
    platform::settle();
    CHECK(file.kind(200, "const") == Kind::keyword);
    file.edit(file.text.line_start(202), 0, "*/");
    platform::settle();
    file.edit(file.text.line_start(200), 0, "/*");
    platform::settle();
    CHECK(file.kind(199, "const") == Kind::keyword);
    CHECK(file.kind(201, "const") == Kind::comment);
    CHECK(file.kind(203, "const") == Kind::keyword);
    CHECK(file.kind(403, "b") == Kind::tag);
    CHECK(file.parts() == "");
}

TEST_CASE("a script in the page around code has its own colours, and the code in the script too") {
    File file("php", R"(<style>
  .shop { color: #333; }
</style>
<ul>
<?php foreach ($items as $item): ?>
  <li class="one"><?= $item->name ?></li>
<?php endforeach; ?>
</ul>
<script>
  const total = "<?= count($items) ?>";
  function add(item) {
    return total + 1; // in cents
  } // end */
</script>
)");
    platform::settle();
    CHECK(file.kind(1, "shop") == Kind::type);
    CHECK(file.kind(4, "foreach") == Kind::keyword);
    CHECK(file.kind(5, "class") == Kind::attribute);
    CHECK(file.kind(9, "const") == Kind::keyword);
    CHECK(file.kind(9, "count") == Kind::function);
    CHECK(file.kind(9, "?>") == Kind::tag);
    CHECK(file.kind(11, "// in") == Kind::comment);
    CHECK(file.parts() == "function add 11-13\n");
    CHECK(file.folds().find("9-13") != std::string::npos);
    // A comment that opens here goes on in the lines below.
    file.edit(file.text.line_start(10), 0, "/*");
    platform::settle();
    CHECK(file.kind(11, "return") == Kind::comment);
    CHECK(file.kind(13, "script") == Kind::tag);
}

TEST_CASE("words of a script that stands in a text are no text any more") {
    File file("yaml", R"(steps:
  - name: Build
    run: |
      docker build -t shop:latest .
  - note: |
      docker build is only a note
)");
    platform::settle();
    CHECK(file.kind(1, "Build") == Kind::string);
    CHECK(file.kind(3, "docker") == Kind::function);
    CHECK(file.kind(3, "build") == Kind::plain);
    CHECK(file.kind(5, "docker") == Kind::string);
}

TEST_CASE("a text with code in the middle of it is read as one") {
    File script("nix", R"({
  shellHook = ''
    echo "Welcome to ${pkgs.hello.name} today" # and no text any more
  '';
})");
    platform::settle();
    CHECK(script.kind(2, "echo") == Kind::function);
    CHECK(script.kind(2, "Welcome") == Kind::string);
    CHECK(test::looks_plain(script.kind(2, "hello")));
    CHECK(script.kind(2, "today") == Kind::string);
    CHECK(script.kind(2, "# and") == Kind::comment);

    File page("javascript", "const row = html`<a href=\"${link}/x\" class=\"b\">`;\n");
    platform::settle();
    CHECK(page.kind(0, "/x") == Kind::string);
    CHECK(page.kind(0, "class") == Kind::attribute);
}

TEST_CASE("a text that names its language behind << has the colours of it, and any other stays a text") {
    constexpr auto kTexts = std::to_array<std::pair<const char*, const char*>>({
        {"ruby", "a = <<~SQL\n  SELECT name\nSQL\nb = <<TEXT\n  select this\nTEXT\n"},
        {"perl", "my $a = <<~SQL;\n  SELECT name\n  SQL\nprint <<TEXT;\n  select this\nTEXT\n"},
        {"php", "<?php $a = <<<SQL\n  SELECT name\n  SQL;\n$b = <<<TEXT\n  select this\n  TEXT;\n"},
        {"shellscript", "psql <<SQL\n  SELECT name\nSQL\ncat <<TEXT\n  select this\nTEXT\n"},
        {"zsh", "psql <<SQL\n  SELECT name\nSQL\ncat <<TEXT\n  select this\nTEXT\n"},
    });
    for (const auto& [language, words] : kTexts) {
        CAPTURE(language);
        File file(language, words);
        platform::settle();
        CHECK(file.kind(1, "SELECT") == Kind::keyword);
        CHECK(file.kind(4, "select") == Kind::string);
    }
}

TEST_CASE("prose keeps its colour and its signs, and only gains") {
    File readme("markdown", "# The *best* `bread`\nFresh, warm (and cheap): see [the plan](plan.md)\n");
    platform::settle();
    CHECK(readme.kind(0, "The") == Kind::heading);
    CHECK(readme.kind(0, "best") == Kind::emphasis);
    CHECK(readme.kind(1, ",") == Kind::plain);
    CHECK(readme.kind(1, "(and") == Kind::plain);
    CHECK(readme.kind(1, "[") == Kind::punctuation);

    File help("julia", "\"One line, of an *order*.\"\nstruct Item\nend\n");
    platform::settle();
    CHECK(help.kind(0, "One") == Kind::string);
    CHECK(help.kind(0, ",") == Kind::string);
    CHECK(help.kind(0, "order") == Kind::emphasis);

    File paper("latex", "\\begin[a]{document}\nBread, cake \\emph{and} more\n\\end{document}\n");
    platform::settle();
    CHECK(paper.kind(1, ",") == Kind::plain);
    CHECK(paper.kind(1, "{") == Kind::punctuation);

    File guide("asciidoc", "= Bread: a *guide*\n\nHot: do _not_ touch.\n");
    platform::settle();
    CHECK(guide.kind(0, ":") == Kind::heading);
    CHECK(guide.kind(2, ":") == Kind::plain);
    CHECK(guide.kind(2, "_not_") == Kind::emphasis);
}

TEST_CASE("a page around code that is there only for a moment leaves no colours") {
    File file("php", "<?php\n$a = $b->c;\n$d = 1;\n");
    platform::settle();
    const test::Coloured before = file.all();
    file.edit(8, 0, "?>");
    platform::settle();
    CHECK(file.kind(2, "$d") == Kind::plain);
    file.edit(8, 2, "");
    platform::settle();
    CHECK(test::first_difference(file.all(), before) == "");
}

TEST_CASE("code in a README without a parser of its own has the simple colours") {
    File file("markdown", "It isn't open /* yet.\n\n```nginx\nlisten 80; # the door\n```\n\n```fsharp\n(* two\nlet *) let x = 3\n```\nlet it be\n");
    platform::settle();
    CHECK(file.kind(3, "listen") == Kind::keyword);
    CHECK(file.kind(3, "80") == Kind::number);
    CHECK(file.kind(3, "door") == Kind::comment);
    CHECK(file.kind(7, "two") == Kind::comment);
    CHECK(file.kind(8, "let *)") == Kind::comment);
    CHECK(file.kind(8, "let x") == Kind::keyword);
    CHECK(file.kind(10, "let") == Kind::plain);
    file.edit(file.text.offset({7, 0}), 2, "");
    platform::settle();
    CHECK(file.kind(8, "let *)") == Kind::keyword);
}

// Each piece is read on its own, and what was read of it is gone before the
// next one. "list" is a type, unless it is a part of something.
TEST_CASE("every small piece of code in a page has its own colours") {
    std::string page = "# Shop\n";
    for (int i = 0; i < 6; ++i) page += "\n```python\ndef total(order: list) -> int:\n    return order.list\n```\n";
    File file("markdown", page);
    platform::settle();
    for (int line = 3; line < file.text.line_count(); line += 5) {
        CHECK(file.kind(line, "def") == Kind::keyword);
        CHECK(file.kind(line, "list") == Kind::type);
        CHECK(test::looks_plain(file.kind(line + 1, "list")));
    }
}
