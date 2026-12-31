#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

using namespace guoi;
using File = test::OpenFile;

TEST_CASE("the functions and classes of a file, with their decorators and without the comments above") {
    File file("python", R"(from dataclasses import dataclass

# Something people buy.
@dataclass
class Item:
    price: int

    @property
    def cost(self) -> int:
        return self.price

def total(order: list[Item]) -> int:
    def one(item):
        return item.cost
    return sum(one(item) for item in order)
)");
    platform::settle();
    CHECK(file.parts() == "type Item 4-10\n  method cost 8-10\nfunction total 12-15\n  function one 13-14\n");
    CHECK(file.colours.symbols()[0].name_range == text::Range{{4, 6}, {4, 10}});
}

TEST_CASE("functions are found however they are written down") {
    File script("typescriptreact", R"(export const App = memo(() => {
  return <p>hello</p>;
});
const total = items.reduce((sum, item) => sum + item.price, 0);
export default class Shop {
  open = () => {
  };
  close() {}
}
interface Item { name: string }
)");
    File code("cpp", R"(namespace shop {
template <class T>
T* find(T* first) { return first; }
struct Order {
    int cost() const { return 1; }
};
int Order::total() {
    return 2;
}
}
typedef struct { int a; } Pair;
)");
    File rust("rust", "#[derive(Clone)]\nstruct Item;\n\nimpl Item {\n    pub fn cost(&self) -> u32 {\n        1\n    }\n}\n");
    platform::settle();
    CHECK(script.parts() == "function App 1-3\ntype Shop 5-9\n  method open 6-7\n  method close 8-8\ntype Item 10-10\n");
    CHECK(code.parts() == "module shop 1-10\n  function find 2-3\n  type Order 4-6\n    method cost 5-5\n  method Order::total 7-9\ntype Pair 11-11\n");
    CHECK(rust.parts() == "type Item 1-2\ntype Item 4-8\n  method cost 5-7\n");
}

TEST_CASE("a fold keeps the line that says what it is and the line that closes it") {
    File file("javascript", R"(import a from "a";
import b from "b";
import c from "c";

// One
// Two
// Three
function add(item) {
  if (item) {
    list.push(
      item,
    );
  } else {
    return [];
  }
}
)");
    platform::settle();
    CHECK(file.folds() == "1-3 5-7 8-15 9-12 10-11 13-14");
}

TEST_CASE("folds of code without brackets, of brackets on their own line and of #if") {
    File python("python", "class A:\n    def one(self):\n        return 1\n\n\n    def two(self):\n        return 2\n\nx = 1\n");
    File code("cpp", "int main()\n{\n    return 1;\n}\n#if A\nint a;\nint b;\n#else\nint c;\nint d;\n#endif\n");
    File go("go", "package a\n\nimport (\n\t\"fmt\"\n\t\"os\"\n\t\"io\"\n)\n");
    platform::settle();
    CHECK(python.folds() == "1-7 2-3 6-7");
    CHECK(code.folds() == "1-3 5-7 8-10");
    CHECK(go.folds() == "3-6");
}

TEST_CASE("folds and functions move with their lines before the parser is asked") {
    File file("python", "import a\n\ndef one():\n    return 1\n\ndef two():\n    return 2\n");
    platform::settle();
    REQUIRE(file.folds() == "3-4 6-7");
    file.edit(0, 0, "# new\n");
    CHECK(file.folds() == "4-5 7-8");
    CHECK(file.parts() == "function one 4-5\nfunction two 7-8\n");
    CHECK(file.colours.symbols()[1].name_range.start == text::Position{6, 4});
    // A line put in just above a function pushes it down.
    file.edit(file.text.line_start(6), 0, "\n");
    CHECK(file.folds() == "4-5 8-9");
    // Lines that are gone take their fold with them.
    file.edit(file.text.line_start(7), file.text.size() - file.text.line_start(7), "");
    CHECK(file.folds() == "4-5");
    CHECK(file.parts() == "function one 4-5\n");
    platform::settle();
    CHECK(file.parts() == "function one 4-5\n");
}

TEST_CASE("two parts that begin in one line after an edit are one fold, the outer one") {
    File file("python", "def one():\n    if ready:\n        return 1\n    return 2\n");
    platform::settle();
    REQUIRE(file.folds() == "1-4 2-3");
    file.edit(file.text.line_end(0), 5, "");
    CHECK(file.folds() == "1-3");
    CHECK(file.parts() == "function one 1-3\n");
}

TEST_CASE("the functions of a script belong to its page") {
    File file("html", "<body>\n<script>\nfunction add(item) {\n  return item;\n}\n</script>\n</body>\n");
    platform::settle();
    CHECK(file.parts() == "function add 3-5\n");
    CHECK(file.folds() == "1-6 2-5 3-4");
}

TEST_CASE("in a file without a parser everything that is indented can be folded") {
    File file("bat", "if exist a (\n  echo one\n  echo two\n)\n");
    platform::settle();
    CHECK(file.folds() == "1-3");
}

TEST_CASE("in a file without a parser a block of comments can be folded") {
    File nano("commands", "# One\n# Two\n# Three\n\n# Four\n# Five\nset autoindent\n");
    File batch("bat", "@echo off\n  rem One\n  REM Two\n  Rem Three\ndir\n");
    File cobol("cobol", "      * One\n      * Two\n      * Three");
    platform::settle();
    CHECK(nano.folds() == "1-3");
    CHECK(batch.folds() == "1-4 2-4");
    CHECK(cobol.folds() == "1-3");
}
