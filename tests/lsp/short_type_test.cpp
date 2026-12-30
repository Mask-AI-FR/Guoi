#include "lsp/short_type.hpp"

#include <doctest/doctest.h>

using namespace guoi::lsp;

TEST_CASE("the list shows only the type of what a server says") {
    CHECK(type_in("def cost() -> int", "cost") == "int");
    CHECK(type_in("name: str", "name") == "str");
    CHECK(type_in("__class__: type[Self@object] (property)", "__class__") == "type[Self@object]");
    CHECK(type_in("later: (x: int) -> str", "later") == "(x: int) -> str");
    CHECK(type_in("(property) Array<{ name: string; price: number; }>.length: number", "length") == "number");
    CHECK(type_in("const cart: {\n    name: string;\n}[]", "cart") == "{ name: string; }[]");
    CHECK(type_in("func(tax int) (int, error)", "Price") == "(int, error)");
    CHECK(type_in("fn(&self, i32) -> Result<(), Error>", "run") == "Result<(), Error>");
    CHECK(type_in("Item.cost() : int", "cost() : int") == "int");
    CHECK(type_in("string", "Name") == "string");
    CHECK(type_in("[2 overloads]", "push_back") == "2 overloads");
    CHECK(type_in("[]string", "names") == "[]string");
}

TEST_CASE("of several signatures the first one counts") {
    const std::string filter = "(method) Array<T>.filter<S>(by: (value: {\n    name: string;\n}) => value is S): S[]\n(method) Array<T>.filter(by: unknown): T[]";
    CHECK(type_in(filter, "filter") == "S[]");
    CHECK(in_one_line(filter) == "Array<T>.filter<S>(by: (value: { name: string; }) => value is S): S[]");
}

TEST_CASE("a place stays as it is, and what the name says already is left out") {
    CHECK(type_in("./cart", "save") == "./cart");
    CHECK(type_in("\"net/http\"", "http") == "\"net/http\"");
    CHECK(type_in("class Item", "Item").empty());
    CHECK(type_in("interface Array<T>", "Array").empty());
    CHECK(type_in("func(a ...any)", "Println").empty());
    CHECK(type_in("", "x").empty());
    CHECK(type_in(")>}", "x") == ")>}");
}

TEST_CASE("the code in front of a help text is found, words are not taken for code") {
    CHECK(first_code("```python\ndef cost() -> int\n```\n---\nPrice.") == "def cost() -> int\n");
    CHECK(first_code("Price, such as\n```python\n1\n```").empty());
    CHECK(first_code("```").empty());
}
