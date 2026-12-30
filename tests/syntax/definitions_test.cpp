// The functions and types of languages without a parser.
#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

using namespace guoi;
using syntax::Kind;
using File = test::OpenFile;

TEST_CASE("without a parser, the word in front of a name says what it is") {
    File fish("fish", "function greet-all --argument name\n    echo hi\nend\n\necho function here\n# function no\n");
    File crystal("crystal", "module Shop\n  class Order\n    private def empty?\n      true\n    end\n  end\nend\n");
    File nim("nim", "proc total(prices: seq[float]): float =\n  for price in prices:\n    result += price\nending = 3\n");
    platform::settle();
    CHECK(fish.parts() == "function greet-all 1-3\n");
    CHECK(fish.kind(0, "greet-all") == Kind::function);
    CHECK(fish.kind(0, "name") == Kind::plain);
    CHECK(crystal.parts() == "module Shop 1-7\n  type Order 2-6\n    method empty? 3-5\n");
    CHECK(nim.parts() == "function total 1-3\n");
}

TEST_CASE("other keywords can stand between the word and the name") {
    File verilog("systemverilog", "module shop #(parameter N = 2) (input clk);\n  function automatic int total(int a);\n    return a;\n  endfunction\nendmodule\n");
    File fortran("fortran", "integer function total(n)\n  type(order) :: one\nend function total\ntype, public :: order\n  integer :: n\nend type order\n");
    File vb("vb", "Public Class Order\n    Private Function Total() As Integer\n        Exit Function\n    End Function\nEnd Class\n");
    platform::settle();
    CHECK(verilog.parts() == "module shop 1-5\n  function total 2-4\n");
    CHECK(fortran.parts() == "function total 1-3\ntype order 4-6\n");
    CHECK(vb.parts() == "type Order 1-5\n  method Total 2-4\n");
}

TEST_CASE("a function goes on below a word that stands as far left as its name") {
    File ada("ada", "procedure Total is\n   Sum : Integer;\nbegin\n   Sum := 1;\nend Total;\n\nprocedure Next is\nbegin\n   null;\nend Next;\n");
    File actionscript("actionscript", "function total():int\n{\n    return 1;\n}\n\nfunction next():int\n{\n    return 2;\n}\n");
    platform::settle();
    CHECK(ada.parts() == "function Total 1-5\nfunction Next 7-10\n");
    CHECK(actionscript.parts() == "function total 1-4\nfunction next 6-9\n");
    CHECK(ada.colours.folds().front() == syntax::Fold{0, 3});
}

TEST_CASE("a small name inside of a function is no part of the file") {
    File fsharp("fsharp", "let total prices =\n    let sum = 0\n    sum\n\ntype Order = { count: int }\n");
    File text("fsharp", "let help () = \"\"\"\ntype a word\n\"\"\"\n(*\ntype of bread\n*)\n");
    platform::settle();
    CHECK(fsharp.parts() == "function total 1-3\ntype Order 5-5\n");
    CHECK(text.parts() == "function help 1-1\n");
}

TEST_CASE("a comment at the left edge does not end a function") {
    File nim("nim", "proc total(): int =\n  one()\n# not now\n  two()\n\n# about the next one\nproc next() =\n  one()\n");
    File crystal("crystal", "class Order\n# nothing yet\nend\n");
    platform::settle();
    CHECK(nim.parts() == "function total 1-4\nfunction next 7-8\n");
    CHECK(crystal.parts() == "type Order 1-3\n");
}

TEST_CASE("a method goes by its own name, and the type of its answer is none") {
    File fsharp("fsharp", "type Order() =\n  member this.Total() =\n    1\n  static member Empty = Order()\n");
    File crystal("crystal", "class Order\n  def self.empty\n  end\nend\n");
    File verilog("systemverilog", "function packet_t receive(int id);\nendfunction\n");
    platform::settle();
    CHECK(fsharp.parts() == "type Order 1-4\n  method Total 2-3\n  method Empty 4-4\n");
    CHECK(crystal.parts() == "type Order 1-4\n  method empty 2-3\n");
    CHECK(verilog.parts() == "function receive 1-2\n");
}

TEST_CASE("the name of a value is no function") {
    File fsharp("fsharp", "let limit = 8\nlet twice = fun x -> 2 * x\nlet name : string = \"\"\n");
    File rescript("rescript", "let limit = 8\nlet total = (a, b) => a + b\n");
    File racket("racket", "(define tax 0.2)\n(define twice (lambda (x) (* 2 x)))\n");
    platform::settle();
    CHECK(fsharp.parts() == "function twice 2-2\n");
    CHECK(fsharp.kind(0, "limit") == Kind::plain);
    CHECK(rescript.parts() == "function total 2-2\n");
    CHECK(racket.parts() == "function twice 2-2\n");
}

TEST_CASE("a word that only speaks about a function makes none") {
    File fish("fish", "echo function here\n");
    File abap("abap", "CALL FUNCTION 'Z_TOTAL'.\nFUNCTION z_total.\nENDFUNCTION.\n");
    File applescript("applescript", "on run argv\n\ttry\n\t\tbeep\n\ton error message\n\tend try\nend run\n");
    File haxe("haxe", "class Order {\n    function run() {\n        return function(a) a;\n    }\n}\n");
    platform::settle();
    CHECK(fish.parts() == "");
    CHECK(abap.parts() == "function z_total 2-3\n");
    CHECK(applescript.parts() == "function run 1-6\n");
    CHECK(haxe.parts() == "type Order 1-5\n  method run 2-4\n");
}

TEST_CASE("a keyword can be a name, and brackets behind a word belong to it") {
    File verilog("systemverilog", "class order;\n  function new(string name);\n  endfunction\n  function logic [7:0] total();\n  endfunction\nendclass\n");
    File fortran("fortran", "real(8) function area(r)\nend function\ninterface add\n  module procedure add_all\nend interface\n");
    File cairo("cairo", "pub(crate) fn total() {\n}\n");
    File vb("vb", "Class Order\n    Public Sub New()\n    End Sub\nEnd Class\n");
    platform::settle();
    CHECK(verilog.parts() == "type order 1-6\n  method new 2-3\n  method total 4-5\n");
    CHECK(fortran.parts() == "function area 1-2\ntype add 3-5\n  method add_all 4-4\n");
    CHECK(cairo.parts() == "function total 1-2\n");
    CHECK(vb.parts() == "type Order 1-4\n  method New 2-3\n");
}

TEST_CASE("a Lisp and a list of steps have their own way to name something") {
    File racket("racket", "(define (total prices)\n  (apply + prices))\n(define tax 0.2)\n");
    File cucumber("cucumber", "Feature: The shop\n  Scenario: Two cakes are sold\n    Given a cake\n  Scenario Outline: Many\n");
    platform::settle();
    CHECK(racket.parts() == "function total 1-2\n");
    CHECK(cucumber.parts() == "heading The shop 1-4\n  heading Two cakes are sold 2-3\n  heading Many 4-4\n");
    CHECK(cucumber.kind(1, "Two cakes") == Kind::heading);
}

TEST_CASE("names that are not there yet are no parts of a file") {
    for (const char* text : {"function", "function ", "function (", "function \"", "function 12", "function ::", "class", "class Order.", "function é"}) {
        File file("haxe", text);
        platform::settle();
        CAPTURE(text);
        CHECK(file.colours.symbols().size() <= 1);
    }
}
