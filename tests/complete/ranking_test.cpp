#include "complete/ranking.hpp"

#include <doctest/doctest.h>

#include <initializer_list>
#include <string>
#include <vector>

using namespace guoi::complete;

namespace {

Candidate candidate(const std::string& label, std::string_view typed, Trust trust = Trust::server, const std::string& order = {}) {
    Candidate out;
    out.item.label = label;
    out.item.order = order;
    out.trust = trust;
    out.typed = typed;
    out.letters = letters_of(label);
    return out;
}

std::vector<Row> rank(std::vector<Candidate>& candidates, const Nearby& nearby, std::size_t most) {
    std::vector<Row> rows;
    add_fitting(rows, candidates, nearby);
    put_in_order(rows, most);
    return rows;
}

std::vector<std::string> labels(const std::vector<Row>& rows) {
    std::vector<std::string> out;
    for (const Row& row : rows) out.push_back(row.candidate->item.label);
    return out;
}

} // namespace

TEST_CASE("the best fit comes first, then what is used close by, then the order of the source") {
    std::vector<Candidate> all = {candidate("sprint", "pri", Trust::server, "1"), candidate("print", "pri", Trust::server, "2"),
                                  candidate("private", "pri", Trust::server, "1"), candidate("price", "pri", Trust::server, "3"),
                                  candidate("quantity", "pri")};
    CHECK(labels(rank(all, {{"price", 2}}, 10)) == std::vector<std::string>{"price", "private", "print", "sprint"});
    CHECK(labels(rank(all, {}, 2)) == std::vector<std::string>{"private", "print"});
}

TEST_CASE("with nothing typed the source decides, the wanted one first") {
    std::vector<Candidate> all = {candidate("name", "", Trust::server, "2"), candidate("cost()", "", Trust::server, "1"),
                                  candidate("price", "", Trust::server, "3")};
    CHECK(labels(rank(all, {{"price", 0}}, 10)) == std::vector<std::string>{"cost()", "name", "price"});
    all[2].item.preferred = true;
    CHECK(labels(rank(all, {}, 10)).front() == "price");
}

TEST_CASE("with nothing typed, names a source finds equally good are in the order of the alphabet") {
    std::vector<Candidate> all = {candidate("find", "", Trust::server, "11"), candidate("at", "", Trust::server, "11"), candidate("Zone", "", Trust::server, "11"),
                                  candidate("fill", "", Trust::server, "11"), candidate("concat", "", Trust::server, "11"), candidate("Fill", "", Trust::server, "11")};
    CHECK(labels(rank(all, {}, 10)) == std::vector<std::string>{"at", "concat", "Fill", "fill", "find", "Zone"});
    // While typing, the shortest is the most complete one.
    all = {candidate("findLast", "fi", Trust::server, "11"), candidate("fill", "fi", Trust::server, "11"), candidate("filter", "fi", Trust::server, "11")};
    CHECK(labels(rank(all, {}, 10)) == std::vector<std::string>{"fill", "filter", "findLast"});
}

TEST_CASE("names a language keeps for itself are put away, unless there is nothing else") {
    std::vector<Candidate> all = {candidate("cost", ""), candidate("__class__", ""), candidate("_cache", ""), candidate("__secret", ""),
                                  candidate("__init__(…)", ""), candidate("__", "")};
    std::vector<Row> rows = rank(all, {}, 10);
    REQUIRE(rows.size() == 6);
    put_away_inner_names(rows);
    CHECK(labels(rows) == std::vector<std::string>{"__", "__secret", "_cache", "cost"});

    std::vector<Candidate> inner = {candidate("__doc__", ""), candidate("__name__", "")};
    rows = rank(inner, {}, 10);
    put_away_inner_names(rows);
    CHECK(labels(rows) == std::vector<std::string>{"__doc__", "__name__"});
}

TEST_CASE("the same word from two sources is offered once") {
    std::vector<Candidate> all = {candidate("order", "or", Trust::word), candidate("order", "or", Trust::server),
                                  candidate("orders", "or", Trust::word)};
    const std::vector<Row> rows = rank(all, {}, 10);
    REQUIRE(rows.size() == 2);
    CHECK(rows[0].candidate->trust == Trust::server);
    // The same name from two modules is two different things.
    all = {candidate("Order", "Or"), candidate("Order", "Or")};
    CHECK(rank(all, {}, 10).size() == 2);
}

TEST_CASE("a function that brings its brackets is the word of the file all the same") {
    std::vector<Candidate> all = {candidate("append", "ap", Trust::word), candidate("append", "ap"), candidate("apply", "ap", Trust::word),
                                  candidate("apply(f)", "ap"), candidate("ape", "ap", Trust::word), candidate("ape.weight", "ap")};
    all[1].item.kind = ItemKind::function;
    all[1].item.insert = "append($1)";
    CHECK(labels(rank(all, {}, 10)) == std::vector<std::string>{"ape.weight", "append", "apply(f)", "ape"});
    // What a keyword begins is not the keyword.
    all = {candidate("if", "i", Trust::keyword), candidate("if", "i")};
    all[1].item.kind = ItemKind::snippet;
    all[1].item.insert = "if ($1) {\n\t$0\n}";
    CHECK(rank(all, {}, 10).size() == 2);
}

TEST_CASE("an outdated name comes after the others") {
    std::vector<Candidate> all = {candidate("substr", "sub"), candidate("substring", "sub")};
    all[0].item.outdated = true;
    CHECK(labels(rank(all, {}, 10)) == std::vector<std::string>{"substring", "substr"});
}

TEST_CASE("a function counts as close by when its name is used without the brackets") {
    std::vector<Candidate> all = {candidate("count()", "co", Trust::server, "1"), candidate("cost(self)", "co", Trust::server, "2")};
    CHECK(labels(rank(all, {{"cost", 1}}, 10)).front() == "cost(self)");
}

TEST_CASE("what stands in front of a name does not bring it closer") {
    std::vector<Candidate> all = {candidate("std::total_order", "tot", Trust::server, "1"), candidate("total", "tot", Trust::server, "2")};
    all[0].item.filter = "total_order";
    CHECK(labels(rank(all, {{"std", 0}, {"total", 2}}, 10)).front() == "total");
}

TEST_CASE("a word the server does not name comes after what it does") {
    std::vector<Candidate> all = {candidate("order_total", "o", Trust::word), candidate("open", "o"), candidate("ord", "o")};
    std::vector<Row> rows;
    add_fitting(rows, all, {{"order_total", 0}});
    std::vector<Row> doubted = rows;
    put_in_order(rows, 10);
    CHECK(labels(rows).front() == "order_total"); // it is close by
    doubt_words(doubted);
    put_in_order(doubted, 10);
    CHECK(labels(doubted).back() == "order_total");
}

TEST_CASE("the chosen row stays where it is when better ones arrive") {
    const auto named = [](const std::string& label) { return candidate(label, {}).item; };
    std::vector<Candidate> all = {candidate("order_total", "o"), candidate("open", "o"), candidate("ord", "o")};
    std::vector<Row> rows = rank(all, {}, 10);
    CHECK(labels(rows) == std::vector<std::string>{"open", "ord", "order_total"});
    CHECK(hold_in_place(rows, named("order_total"), 0) == 0);
    CHECK(labels(rows) == std::vector<std::string>{"order_total", "open", "ord"});
    CHECK(hold_in_place(rows, named("open"), 9) == 2);
    CHECK(hold_in_place(rows, named("gone"), 1) == 0);
}

TEST_CASE("the chosen word stays chosen when the server knows it as a function") {
    std::vector<Candidate> all = {candidate("open", "o"), candidate("order(…)", "o")};
    all[1].item.insert = "order($1)";
    const std::vector<Row> rows = rank(all, {}, 10);
    CHECK(find_row(rows, candidate("order", {}).item) == 1);
    CHECK(find_row(rows, all[1].item) == 1);
    CHECK(find_row(rows, candidate("ord", {}).item) == -1);
}

TEST_CASE("one name from several modules: the short way comes first, and the chosen one stays chosen") {
    const auto from = [](const std::string& module) {
        Candidate out = candidate("useLink", "use", Trust::server, "16");
        out.item.detail = module;
        return out;
    };
    std::vector<Candidate> all = {from("next/dist/client/link"), from("next/link"), from("next/dist/link"), from("next/line")};
    std::vector<Row> rows = rank(all, {}, 10);
    std::vector<std::string> modules;
    for (const Row& row : rows) modules.push_back(row.candidate->item.detail);
    CHECK(modules == std::vector<std::string>{"next/line", "next/link", "next/dist/link", "next/dist/client/link"});
    CHECK(find_row(rows, all[0].item) == 3);
    CHECK(hold_in_place(rows, all[2].item, 0) == 0);
    CHECK(rows.front().candidate->item.detail == "next/dist/link");
    CHECK(find_row(rows, from("a module that is gone").item) == 0); // the name is still right
}

TEST_CASE("a word typed to its end offers its snippet first, before that the keyword") {
    std::vector<Candidate> all = {candidate("for", "fo", Trust::keyword), candidate("for", "fo", Trust::keyword)};
    all[1].item.snippet = true;
    all[1].item.insert = "for ${1:item} in $2:";
    CHECK_FALSE(rank(all, {}, 10).front().candidate->item.snippet);
    for (Candidate& one : all) one.typed = "for";
    CHECK(rank(all, {}, 10).front().candidate->item.snippet);
    CHECK(is_whole(all[0]));
    CHECK_FALSE(is_whole(all[1]));
}
