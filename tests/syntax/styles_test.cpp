// Style sheets as people write them today. CSS and SCSS share a parser, and
// Less has its own.
#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

using namespace guoi;
using syntax::Kind;
using File = test::OpenFile;

TEST_CASE("a style sheet with ranges, nesting and open addresses has its colours") {
    File sheet("css", R"(@media (600px <= width < 900px) {
  .shop > .item:has(img) { background: url(./bread.png) #fafafa; }
}
@container card (min-width: 20rem) { p { width: calc(100% - 2rem); } }
.item { color: var(--main, red); &:hover { margin: -1px; } }
)");
    platform::settle();
    CHECK(sheet.kind(0, "@media") == Kind::keyword);
    CHECK(sheet.kind(0, "600px") == Kind::number);
    CHECK(sheet.kind(0, "900px") == Kind::number);
    CHECK(sheet.kind(1, "item") == Kind::type);
    CHECK(sheet.kind(1, "has") == Kind::keyword);
    CHECK(sheet.kind(1, "img") == Kind::tag);
    CHECK(sheet.kind(1, "./bread.png") == Kind::string);
    CHECK(sheet.kind(1, "#fafafa") == Kind::number);
    CHECK(sheet.kind(3, "@container") == Kind::keyword);
    CHECK(sheet.kind(3, "calc") == Kind::function);
    CHECK(sheet.kind(4, "hover") == Kind::keyword);
    CHECK(sheet.kind(4, "-1px") == Kind::number);
    CHECK(sheet.folds() == "1-2");
}

TEST_CASE("SCSS and Less have the colours of CSS and those of their own words") {
    File scss("scss", R"(@use "sass:map";
$sizes: (small: 4px, big: 8px);
.shop { &__item { width: map.get($sizes, small); @include wide($gap: 2px); } }
)");
    File less("less", R"(@gap: 4px;
.round(@size: 2px) when (@size > 1) { border-radius: @size; }
.shop { .round(3px); &:hover { color: darken(#336699, 10%); } }
)");
    platform::settle();
    CHECK(scss.kind(0, "@use") == Kind::keyword);
    CHECK(scss.kind(1, "8px") == Kind::number);
    CHECK(test::looks_plain(scss.kind(1, "$sizes")));
    CHECK(scss.kind(2, "__item") == Kind::type);
    CHECK(scss.kind(2, "map.get") == Kind::function);
    CHECK(scss.kind(2, "wide") == Kind::function);
    CHECK(test::looks_plain(less.kind(0, "@gap")));
    CHECK(less.kind(1, "when") == Kind::keyword);
    CHECK(less.kind(2, "shop") == Kind::type);
    CHECK(less.kind(2, ".round") == Kind::function);
    CHECK(less.kind(2, "#336699") == Kind::number);
}

TEST_CASE("a page and a fence in Markdown find the parser of CSS under its own name") {
    File page("html", "<style>\n  .a > b { color: #333 }\n</style>\n");
    File text("markdown", "```css\n.a > b { color: #333 }\n```\n");
    platform::settle();
    CHECK(page.kind(1, "a ") == Kind::type);
    CHECK(page.kind(1, "#333") == Kind::number);
    CHECK(text.kind(1, "a ") == Kind::type);
    CHECK(text.kind(1, "#333") == Kind::number);
}
