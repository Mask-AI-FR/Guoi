#include "syntax/symbols.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>

namespace guoi::syntax {

namespace {

constexpr std::string_view kMark = "symbol.";
constexpr std::string_view kInside = "symbol.inside";
constexpr std::string_view kEnd = "symbol.end";
constexpr std::size_t kLongestName = 120;

std::optional<SymbolKind> kind_of(std::string_view name) {
    if (!name.starts_with(kMark)) return std::nullopt;
    name.remove_prefix(kMark.size());
    if (name == "function") return SymbolKind::function;
    if (name == "method") return SymbolKind::method;
    if (name == "type") return SymbolKind::type;
    if (name == "constant") return SymbolKind::constant;
    if (name == "variable") return SymbolKind::variable;
    if (name == "module") return SymbolKind::module;
    if (name == "heading") return SymbolKind::heading;
    return SymbolKind::other;
}

template <std::size_t size>
bool is_one_of(TSNode node, const std::array<std::string_view, size>& types) {
    return !ts_node_is_null(node) && std::ranges::find(types, std::string_view(ts_node_type(node))) != types.end();
}

// What people see as one piece can be more than the definition itself: the
// decorators or the line with its types above it, "export" before it.
int first_line_of(TSNode node, Surroundings& around) {
    constexpr auto kAround = std::to_array<std::string_view>(
        {"decorated_definition", "export_statement", "template_declaration", "ambient_declaration", "declaration_with_attrs"});
    constexpr auto kAbove = std::to_array<std::string_view>(
        {"attribute_item", "decorator", "annotation", "attribute_list", "attributes", "type_annotation", "signature"});
    std::span<const TSNode> outer = around.of(node);
    for (; !outer.empty() && is_one_of(outer.back(), kAround); outer = outer.first(outer.size() - 1)) node = outer.back();
    int line = static_cast<int>(ts_node_start_point(node).row);
    for (TSNode above = ts_node_prev_sibling(node); is_one_of(above, kAbove); above = ts_node_prev_sibling(above)) {
        line = static_cast<int>(ts_node_start_point(above).row);
    }
    return line;
}

int last_line_of(TSNode node) {
    const TSPoint end = ts_node_end_point(node);
    const auto start = ts_node_start_point(node).row;
    // A piece that ends with its line break does not reach into the next line.
    return static_cast<int>(end.column == 0 && end.row > start ? end.row - 1 : end.row);
}

bool blank(char c) { return c == '\n' || c == '\t' || c == ' '; }

// "Order::cost" over two lines becomes one line.
std::string on_one_line(std::string_view name) {
    std::string out;
    for (const char c : name.substr(0, kLongestName)) {
        if (!blank(c)) out += c;
        else if (!out.empty() && out.back() != ' ') out += ' ';
    }
    // A letter of several bytes may have been cut.
    while (name.size() > kLongestName && !out.empty() && (static_cast<unsigned char>(out.back()) & 0x80) != 0) out.pop_back();
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// Without the signs around it: executable('shop'), def "shop open".
void take_off_quotes(Symbol& symbol) {
    constexpr std::string_view kQuotes = "\"'`";
    const std::string& name = symbol.name;
    const bool has_quotes = name.size() > 2 && name.front() == name.back() && kQuotes.find(name.front()) != std::string_view::npos;
    if (!has_quotes) return;
    symbol.name = name.substr(1, name.size() - 2);
    ++symbol.name_range.start.column;
    --symbol.name_range.end.column;
}

template <class Visit>
void each_match(const SymbolSource& from, Visit visit) {
    const Query& query = from.grammar.symbols();
    if (!query || !from.tree) return;
    const TSNode root = ts_tree_root_node(from.tree);
    NodeText words(from.text);
    Surroundings around(root);
    const Cursor cursor = new_cursor();
    const auto stopped = [](TSQueryCursorState* state) {
        const Pause& stop = *static_cast<const Pause*>(state->payload);
        return stop && stop();
    };
    const TSQueryCursorOptions options{const_cast<Pause*>(&from.stop), stopped};
    ts_query_cursor_exec_with_options(cursor.get(), query.get(), root, &options);
    TSQueryMatch match;
    while (ts_query_cursor_next_match(cursor.get(), &match)) {
        if (query.holds(match, words, around)) visit(match, words, around);
    }
}

// Several patterns can find one thing, and "typedef struct Order {...} Order;"
// is one thing with two names. The widest look at it is the best.
bool same_thing(const Symbol& wider, const Symbol& symbol) {
    const bool same_lines = wider.first_line == symbol.first_line && wider.last_line == symbol.last_line;
    return wider.name_range == symbol.name_range || (same_lines && wider.kind == symbol.kind && wider.name == symbol.name);
}

// Haskell, Erlang and Elixir write a function as several rules, one below the
// other: "sign 0 = ...", "sign n = ...". For the reader that is one function.
bool goes_on(const Symbol& before, const Symbol& symbol) {
    const bool can_do = symbol.kind == SymbolKind::function || symbol.kind == SymbolKind::method;
    return can_do && before.kind == symbol.kind && before.name == symbol.name && symbol.first_line == before.last_line + 1;
}

} // namespace

bool add_symbols(const SymbolSource& from, std::vector<FoundSymbol>& found) {
    const std::vector<std::string>& names = from.grammar.symbols().names();
    each_match(from, [&](const TSQueryMatch& match, NodeText& words, Surroundings& around) {
        std::optional<TSNode> whole;
        std::optional<TSNode> name;
        std::optional<TSNode> end;
        SymbolKind kind = SymbolKind::other;
        for (std::uint16_t i = 0; i < match.capture_count; ++i) {
            const std::string& capture = names[match.captures[i].index];
            if (capture == "name" && !name) name = match.captures[i].node;
            if (capture == kInside) return;
            if (capture == kEnd) {
                end = match.captures[i].node;
            } else if (const auto known = kind_of(capture)) {
                whole = match.captures[i].node;
                kind = *known;
            }
        }
        if (!whole || !name) return;
        if (!end) end = whole;
        const text::Range place{position(ts_node_start_point(*name)), position(ts_node_end_point(*name))};
        Symbol symbol{on_one_line(words.of(*name)), kind, place, first_line_of(*whole, around), last_line_of(*end), 0};
        take_off_quotes(symbol);
        found.push_back({std::move(symbol), ts_node_start_byte(*whole), ts_node_end_byte(*end)});
    });
    return !from.stop || !from.stop();
}

std::vector<TSNode> parts_with_symbols(const SymbolSource& from) {
    std::vector<TSNode> out;
    each_match(from, [&](const TSQueryMatch& match, NodeText&, Surroundings&) {
        for (std::uint16_t i = 0; i < match.capture_count; ++i) {
            if (from.grammar.symbols().names()[match.captures[i].index] == kInside) out.push_back(match.captures[i].node);
        }
    });
    return out;
}

std::vector<Symbol> tidy(std::vector<FoundSymbol> found) {
    std::ranges::sort(found, [](const FoundSymbol& a, const FoundSymbol& b) { return a.from != b.from ? a.from < b.from : a.to > b.to; });
    std::vector<Symbol> out;
    struct Around {
        std::uint32_t to = 0;
        std::size_t index = 0;
    };
    std::vector<Around> around;
    std::vector<std::size_t> latest; // the last piece of each depth
    for (FoundSymbol& next : found) {
        while (!around.empty() && around.back().to <= next.from) around.pop_back();
        Symbol& symbol = next.symbol;
        // Several looks at one thing lie right around each other.
        const auto closest = around | std::views::reverse | std::views::take(8);
        const bool twice = std::ranges::any_of(closest, [&](const Around& outer) { return same_thing(out[outer.index], symbol); });
        if (symbol.name.empty() || twice) continue;
        symbol.depth = static_cast<int>(around.size());
        const bool in_type = !around.empty() && out[around.back().index].kind == SymbolKind::type;
        if (symbol.kind == SymbolKind::function && in_type) symbol.kind = SymbolKind::method;
        if (latest.size() > around.size() && goes_on(out[latest[around.size()]], symbol)) {
            const std::size_t first = latest[around.size()];
            out[first].last_line = symbol.last_line;
            around.push_back({next.to, first});
            continue;
        }
        latest.resize(around.size());
        latest.push_back(out.size());
        around.push_back({next.to, out.size()});
        out.push_back(std::move(symbol));
    }
    // Decorators can lift a piece above its neighbour's first line.
    std::ranges::stable_sort(out, {}, &Symbol::first_line);
    return out;
}

std::vector<Fold> stretch_headings(std::vector<Symbol>& symbols, const Shape& shape) {
    std::vector<Fold> folds;
    int next = shape.line_count(); // where the heading below this one stands
    for (auto symbol = symbols.rbegin(); symbol != symbols.rend(); ++symbol) {
        if (symbol->kind != SymbolKind::heading) continue;
        if (symbol->last_line == symbol->first_line && next > symbol->first_line) {
            symbol->last_line = std::max(symbol->first_line, shape.without_blanks(next - 1));
            if (symbol->last_line > symbol->first_line) folds.push_back({symbol->first_line, symbol->last_line});
        }
        next = symbol->first_line;
    }
    return folds;
}

} // namespace guoi::syntax
