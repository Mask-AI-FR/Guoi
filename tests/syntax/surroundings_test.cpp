#include "syntax/grammar.hpp"
#include "syntax/language.hpp"
#include "syntax/samples.hpp"
#include "syntax/tree.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <random>
#include <string>
#include <vector>

using namespace guoi;

namespace {

bool is_empty(TSNode node) { return ts_node_start_byte(node) == ts_node_end_byte(node); }

std::vector<TSNode> all_nodes(const TSTree* tree) {
    std::vector<TSNode> out{ts_tree_root_node(tree)};
    for (std::size_t i = 0; i < out.size(); ++i) {
        const TSNode node = out[i];
        for (std::uint32_t child = 0; child < ts_node_child_count(node); ++child) out.push_back(ts_node_child(node, child));
    }
    return out;
}

syntax::Tree parsed(const syntax::Grammar& grammar, const std::string& text) {
    const syntax::Parser parser = syntax::new_parser(grammar.language);
    return syntax::parse(parser.get(), text::Text(text), nullptr, {});
}

} // namespace

TEST_CASE("what lies around a node is what tree-sitter says, in whatever order somebody asks") {
    for (const test::Sample& sample : test::samples()) {
        const syntax::Language& language = syntax::language_by_id(sample.language);
        if (language.parser.empty()) continue;
        CAPTURE(sample.language);
        const auto grammar = syntax::grammar(language.parser);
        REQUIRE(grammar);
        const syntax::Tree tree = parsed(*grammar, sample.text);
        std::vector<TSNode> nodes = all_nodes(tree.get());
        std::erase_if(nodes, is_empty);
        syntax::Surroundings around(ts_tree_root_node(tree.get()));
        const auto wrong = [&] {
            return std::ranges::count_if(nodes, [&](TSNode node) {
                const TSNode parent = ts_node_parent(node);
                const TSNode found = around.parent(node);
                return ts_node_is_null(parent) ? !ts_node_is_null(found) : !ts_node_eq(parent, found);
            });
        };
        CHECK(wrong() == 0);
        std::ranges::reverse(nodes);
        CHECK(wrong() == 0);
        std::ranges::shuffle(nodes, std::mt19937(1));
        CHECK(wrong() == 0);
    }
}

TEST_CASE("the way to a node begins with the whole file, and an empty node has none") {
    const auto grammar = syntax::grammar("javascript");
    REQUIRE(grammar);
    const syntax::Tree tree = parsed(*grammar, "call(1;\n"); // the parser adds the missing ")"
    const TSNode root = ts_tree_root_node(tree.get());
    syntax::Surroundings around(root);
    CHECK(around.of(root).empty());
    const TSNode number = ts_node_descendant_for_byte_range(root, 5, 6);
    REQUIRE(ts_node_type(number) == std::string("number"));
    CHECK(ts_node_eq(around.of(number).front(), root));
    CHECK(ts_node_type(around.of(number).back()) == std::string("arguments"));
    const std::vector<TSNode> nodes = all_nodes(tree.get());
    const auto missing = std::ranges::find_if(nodes, ts_node_is_missing);
    REQUIRE(missing != nodes.end());
    CHECK(around.of(*missing).empty());
    CHECK(ts_node_is_null(around.parent(*missing)));
}
