// What means the same looks the same in every language, whatever its parser
// says about it.
#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

#include <array>
#include <deque>
#include <string_view>

using namespace guoi;
using syntax::Kind;
using File = test::OpenFile;

namespace {

struct Place {
    std::string_view language;
    std::string_view text;
    std::string_view word; // where it stands in the last line for the first time
    Kind kind = Kind::plain;
};

template <std::size_t kCount>
void check(const std::array<Place, kCount>& places) {
    std::deque<File> files; // open at the same time, so that the parsers load side by side
    for (const Place& place : places) files.emplace_back(place.language, place.text);
    platform::settle();
    for (std::size_t i = 0; i < kCount; ++i) {
        const File& file = files[i];
        const Place& place = places[i];
        CAPTURE(place.language);
        CAPTURE(place.text);
        CAPTURE(place.word);
        const Kind kind = file.kind(file.text.line_count() - 1, place.word);
        if (place.kind == Kind::plain) CHECK(test::looks_plain(kind));
        else CHECK(kind == place.kind);
    }
}

} // namespace

TEST_CASE("only the last name in front of the brackets is called") {
    check(std::to_array<Place>({
        {"python", "x.item.sum(1)", "sum", Kind::function},
        {"python", "x.item.sum(1)", "item"},
        {"javascript", "x.item.sum(1)", "sum", Kind::function},
        {"javascript", "x.item.sum(1)", "item"},
        {"typescript", "x?.item?.sum(1)", "sum", Kind::function},
        {"go", "package a\nfunc f() { x.item.sum(1) }", "sum", Kind::function},
        {"rust", "fn f() { shop::item::sum(1); }", "sum", Kind::function},
        {"rust", "fn f() { shop::item::sum(1); }", "item"},
        {"c", "int f(void) { x->item.sum(1); }", "sum", Kind::function},
        {"cpp", "int f() { std::ranges::sort(x); }", "sort", Kind::function},
        {"cpp", "int f() { std::ranges::sort(x); }", "ranges"},
        {"cpp", "void shop::order::Basket::add() {}", "add", Kind::function},
        {"java", "class A { void f() { x.item.sum(1); } }", "sum", Kind::function},
        {"kotlin", "fun f() { x.item.sum(1) }", "sum", Kind::function},
        {"kotlin", "fun f() { x.arrayOf<Int>(1) }", "arrayOf", Kind::function},
        {"swift", "func f() { x.item.sum(1) }", "sum", Kind::function},
        {"swift", "func f() { items[index] }", "items"},
        {"csharp", "class A { void F() { X.Item.Sum(1); } }", "Sum", Kind::function},
        {"php", "<?php\n$x->item->sum(1);", "sum", Kind::function},
        {"ruby", "x.item.sum(1)", "sum", Kind::function},
        {"dart", "void f() { x.item.sum(1); }", "sum", Kind::function},
        {"dart", "void f() { x.item.sum(1); }", "item"},
        {"dart", "void f() { super.initState(); }", "initState", Kind::function},
        {"scala", "object A { x.item.sum(1) }", "sum", Kind::function},
        {"lua", "x.item.sum(1)", "sum", Kind::function},
        {"r", "x$item$sum(1)", "sum", Kind::function},
        {"julia", "x.item.sum(1)", "sum", Kind::function},
        {"elixir", "x.item.sum(1)", "sum", Kind::function},
        {"elixir", "x.item.price", "price"},
        {"wgsl", "fn f() {\n  draw(1); }", "draw", Kind::function},
        {"solidity", "contract A { function f() public { x.item.sum(1); } }", "sum", Kind::function},
    }));
}

TEST_CASE("a called name with a big letter makes one of its kind") {
    check(std::to_array<Place>({
        {"python", "x.Item(1)", "Item", Kind::type},
        {"javascript", "new x.Item(1)", "Item", Kind::type},
        {"javascript", "class A extends x.Item {}", "Item", Kind::type},
        {"typescript", "a instanceof x.Item", "Item", Kind::type},
        {"rust", "fn f() { Shape::Circle(1.0); }", "Circle", Kind::type},
        {"kotlin", "fun f() { x.Item(1) }", "Item", Kind::type},
        {"swift", "func f() { x.Item(1) }", "Item", Kind::type},
        {"dart", "void f() { x.Item(1); }", "Item", Kind::type},
        {"scala", "object A { x.Item(1) }", "Item", Kind::type},
        {"julia", "x.Item(1)", "Item", Kind::type},
    }));
}

TEST_CASE("the packages in front of a type are plain, and the type is not") {
    check(std::to_array<Place>({
        {"java", "class A extends java.util.Base {}", "util"},
        {"java", "class A extends java.util.Base {}", "Base", Kind::type},
        {"kotlin", "val a: java.util.Base = b", "util"},
        {"kotlin", "val a: java.util.Base = b", "Base", Kind::type},
        {"csharp", "class A : Shop.Base {}", "Base", Kind::type},
        {"csharp", "class A { void F() { try { } catch (Shop.Error e) { } } }", "Error", Kind::type},
        {"php", "<?php\nclass A extends \\Shop\\Base {}", "Shop"},
        {"php", "<?php\nclass A extends \\Shop\\Base {}", "Base", Kind::type},
        {"dart", "void f(shop.Base a) {}", "shop"},
        {"dart", "void f(shop.Base a) {}", "Base", Kind::type},
    }));
}

TEST_CASE("a type has its colour also where a value or a name could stand") {
    check(std::to_array<Place>({
        {"cpp", "template <class T>\nconcept Priced = sizeof(T) > 4;", "Priced", Kind::type},
        {"cpp", "template <class T>\nconcept Priced = sizeof(T) > 4;", "T", Kind::type},
        {"c", "int size = sizeof(Order);", "Order", Kind::type},
        {"c", "int size = sizeof(order_t);", "order_t", Kind::type},
        {"c", "int size = sizeof(ORDERS);", "ORDERS", Kind::constant},
        {"c", "int size = sizeof(order);", "order"},
        {"luau", "type Basket = { Item }", "Item", Kind::type},
        {"luau", "type Basket = { Name: Item }", "Item", Kind::type},
        {"luau", "type Basket = { Name: Item }", "Name"},
    }));
}

TEST_CASE("the arrow in a text of PHP is as quiet as in the code around it") {
    check(std::to_array<Place>({
        {"php", "<?php\n$a = \"{$x->item->sum(1)}\";", "->sum"},
        {"php", "<?php\n$a = \"{$x?->sum(1)}\";", "?->"},
        {"php", "<?php\n$a = \"{$x->sum(1)}\";", "sum", Kind::function},
    }));
}

TEST_CASE("names for the thing itself read like any other name") {
    check(std::to_array<Place>({
        {"python", "class A:\n    def f(self): return self.x", "self."},
        {"javascript", "class A { f() { return this.x } }", "this"},
        {"javascript", "class A extends B { f() { return super.x } }", "super"},
        {"typescript", "class A { f() { return this.x } }", "this"},
        {"java", "class A { int f() { return this.x; } }", "this"},
        {"java", "class A { int f() { return super.x; } }", "super"},
        {"kotlin", "class A { fun f() = super.x }", "super"},
        {"csharp", "class A { int F() { return this.x; } }", "this"},
        {"csharp", "class A { int F() { return base.x; } }", "base"},
        {"cpp", "struct A { int f() { return this->x; } };", "this"},
        {"rust", "impl A { fn f(&self) -> u8 { self.x } }", "self.x"},
        {"swift", "class A { func f() { super.x } }", "super"},
        {"dart", "class A { int f() => super.x; }", "super"},
        {"scala", "class A { def f = super.x }", "super"},
        {"ruby", "class A\n  def f = self.x", "self"},
        {"php", "<?php\nclass A { function f() { return $this->x; } }", "this"},
    }));
}
