#include "syntax/folds.hpp"

#include "syntax/scanner.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace guoi::syntax {

namespace {

// A comment or a group of imports with fewer lines hides nothing worth it.
constexpr int kSeveral = 3;

// What a node is for folding, told by its name in the grammar.
enum class Role : std::uint8_t {
    other,
    comment,
    import,
    whole,     // its content need not be indented: a chapter, a [section], a tag
    entry,     // "name: value": as "whole", but what is deeper always belongs to it
    condition, // "#if": ends at "#else" or "#endif"
    clause,    // "#else"
};

bool has(std::string_view text, std::string_view part) { return text.find(part) != std::string_view::npos; }

bool is_import(std::string_view type) { return has(type, "import") || has(type, "include") || type.starts_with("use_") || type.starts_with("using_"); }

Role role_of(std::string_view type) {
    constexpr auto kWhole = std::to_array<std::string_view>(
        {"section", "subsection", "subsubsection", "chapter", "part", "table", "table_array_element", "element", "jsx_element",
         "script_element", "style_element", "template_element", "fenced_code_block"});
    if (std::ranges::find(kWhole, type) != kWhole.end() || type.ends_with("_environment")) return Role::whole;
    if (type == "block_mapping_pair") return Role::entry;
    if (has(type, "comment") || type == "pod") return Role::comment; // "pod" is the manual inside of a Perl file
    if (type.starts_with("preproc_if")) return Role::condition;
    if (type.starts_with("preproc_el")) return Role::clause;
    return is_import(type) ? Role::import : Role::other;
}

bool brackets(TSNode node) {
    const std::uint32_t count = ts_node_child_count(node);
    if (count < 2) return false;
    const std::string_view open = ts_node_type(ts_node_child(node, 0));
    const std::string_view close = ts_node_type(ts_node_child(node, count - 1));
    return (open == "{" && close == "}") || (open == "(" && close == ")") || (open == "[" && close == "]") || (open == "${" && close == "}");
}

// Enough of a line to see how it begins.
std::string start_of(const text::Text& text, const Shape& shape, int line) {
    constexpr std::size_t kLongestSign = 8;
    const std::size_t from = text.line_start(line) + static_cast<std::size_t>(shape.first_column(line));
    return text.slice(from, std::min(from + kLongestSign, text.line_end(line)));
}

// Goes through all nodes of several lines, without calling itself: a text of a
// hundred thousand open brackets is a tree just as deep.
class Walk {
public:
    Walk(const FoldSource& from, std::vector<Fold>& folds) : m_shape(from.shape), m_stop(from.stop), m_folds(folds) {
        const std::uint32_t count = ts_language_symbol_count(from.language);
        for (std::uint32_t i = 0; i < count; ++i) {
            m_roles.push_back(role_of(ts_language_symbol_name(from.language, static_cast<TSSymbol>(i))));
        }
    }

    bool run(TSNode root) {
        constexpr int kBetweenLooks = 4096;
        TSTreeCursor cursor = ts_tree_cursor_new(root);
        m_levels.assign(1, {});
        TSNode node = root;
        bool down = ts_tree_cursor_goto_first_child(&cursor);
        bool done = false;
        for (int i = 1; !done && (i % kBetweenLooks != 0 || !m_stop || !m_stop()); ++i) {
            if (down) m_levels.push_back({.parent = node, .fold_around = m_last_fold});
            node = ts_tree_cursor_current_node(&cursor);
            down = visit(node) && ts_tree_cursor_goto_first_child(&cursor);
            if (!down) done = !go_on(cursor);
        }
        ts_tree_cursor_delete(&cursor);
        return done;
    }

private:
    static constexpr int kNowhere = -2;

    // The children of one node, and neighbours of one kind among them: lines of
    // comments, or imports.
    struct Level {
        TSNode parent{};
        Role run = Role::other;
        int first = 0;
        int last = 0;
        int count = 0;
        int fold_around = kNowhere; // where the part around these neighbours is folded
    };

    [[nodiscard]] Role role(TSNode node) const {
        const TSSymbol symbol = ts_node_symbol(node);
        return symbol < m_roles.size() ? m_roles[symbol] : Role::other; // not so for an error
    }

    // To the next node behind this one, however far up. False at the end.
    bool go_on(TSTreeCursor& cursor) {
        while (!ts_tree_cursor_goto_next_sibling(&cursor)) {
            end_run(m_levels.back());
            m_levels.pop_back();
            if (m_levels.size() <= 1 || !ts_tree_cursor_goto_parent(&cursor)) return false;
        }
        return true;
    }

    // True when there may be something to fold inside.
    bool visit(TSNode node) {
        const int first = static_cast<int>(ts_node_start_point(node).row);
        const TSPoint end = ts_node_end_point(node);
        // Many nodes end with their line break, and a tag such as <link> where
        // the next one begins: that is not one more line.
        int last = static_cast<int>(end.row);
        if (last > first && static_cast<int>(end.column) <= m_shape.first_column(last)) --last;
        const Role here = role(node);
        follow_run(here, first, last);
        if (last == first) return false;
        add(node, here, first, last);
        return true;
    }

    void add(TSNode node, Role here, int first, int last) {
        last = std::min(m_shape.without_blanks(last), m_shape.line_count() - 1);
        const int visible = m_shape.closes(last) ? last - 1 : last;
        if (here == Role::comment) push(first, last);
        else if (here == Role::whole) push(first, has_title(node) ? visible : first);
        else if (here == Role::entry) push(first, end_of_entry(first, visible));
        else if (here == Role::condition || here == Role::clause) push(first, end_of_branch(node, here, last));
        else if (brackets(node)) push(header(node, first), visible);
        else push(first, std::min(visible, m_shape.last_deeper(first)));
    }

    // What stands before the first title of a README is a section too, but one
    // without a line that could stand for it. In reStructuredText a section is
    // no more than its title between two lines of "=".
    static bool has_title(TSNode node) {
        if (ts_node_type(node) != std::string_view("section")) return true;
        const TSNode first = ts_node_child(node, 0);
        const std::string_view start = ts_node_type(first);
        if (!ts_node_is_named(first)) return start != "adornment";
        return has(start, "heading") || has(start, "name");
    }

    // The parser does not see "{{ include "labels" }}". Such a line belongs to
    // the entry above when it is deeper, and "{{ end }}" below it does not.
    [[nodiscard]] int end_of_entry(int first, int last) const {
        while (last > first && m_shape.first(last) == '{' && m_shape.indent(last) <= m_shape.indent(first)) --last;
        return std::max(last, m_shape.last_deeper(first));
    }

    // "{" alone on its line belongs to the line above, which says what it is.
    [[nodiscard]] int header(TSNode node, int first) const {
        const TSPoint start = ts_node_start_point(node);
        const bool begins_line = m_shape.first_column(first) == static_cast<int>(start.column);
        if (!begins_line || first == 0 || m_shape.blank(first - 1)) return first;
        const TSNode parent = m_levels.back().parent;
        const bool is_file = m_levels.size() <= 2; // the first level holds the file itself
        const bool goes_on = !is_file && !brackets(parent) && static_cast<int>(ts_node_start_point(parent).row) < first;
        return goes_on ? first - 1 : first;
    }

    [[nodiscard]] int end_of_branch(TSNode node, Role here, int last) const {
        const std::uint32_t count = ts_node_child_count(node);
        // The next branch is one of the last children.
        for (std::uint32_t i = count; i > 0 && count - i < 3; --i) {
            const TSNode child = ts_node_child(node, i - 1);
            if (role(child) == Role::clause) return static_cast<int>(ts_node_start_point(child).row) - 1;
        }
        const bool has_end = here == Role::condition && m_shape.first(last) == '#';
        return has_end ? last - 1 : last;
    }

    void follow_run(Role here, int first, int last) {
        Level& level = m_levels.back();
        const bool counts = here == Role::comment || here == Role::import;
        // An empty line between two groups of imports is normal, between two
        // comments it means that they say different things.
        const int gap = here == Role::import ? 2 : 1;
        if (counts && level.run == here && first > level.last && first <= level.last + gap) {
            level.last = last;
            ++level.count;
            return;
        }
        if (!counts && first <= level.last && level.count > 0) return; // a line break or ";" behind it
        end_run(level);
        if (counts) level = {level.parent, here, first, last, 1, level.fold_around};
    }

    void end_run(Level& level) {
        const bool several = level.count > 1 && level.last - level.first + 1 >= kSeveral;
        // "import (" folds all of them already.
        if (several && level.first != level.fold_around + 1) push(level.first, level.last);
        level = {.parent = level.parent, .fold_around = level.fold_around};
    }

    void push(int first, int last) {
        m_last_fold = last > first ? first : kNowhere;
        if (last > first) m_folds.push_back({first, last});
    }

    const Shape& m_shape;
    const Pause& m_stop;
    std::vector<Fold>& m_folds;
    std::vector<Role> m_roles;
    std::vector<Level> m_levels;
    int m_last_fold = kNowhere;
};

} // namespace

bool add_folds(const FoldSource& from, std::vector<Fold>& folds) { return Walk(from, folds).run(ts_tree_root_node(from.tree)); }

void add_folds(const Language& language, const text::Text& text, const Shape& shape, std::vector<Fold>& folds) {
    int first_comment = 0; // of those right above
    for (int line = 0; line <= shape.line_count(); ++line) {
        const bool is_end = line == shape.line_count();
        if (!is_end && !shape.blank(line)) {
            const int last = shape.last_deeper(line);
            if (last > line) folds.push_back({line, last});
            if (is_comment(language, start_of(text, shape, line))) continue;
        }
        if (line - first_comment >= kSeveral) folds.push_back({first_comment, line - 1});
        first_comment = line + 1;
    }
}

void tidy(std::vector<Fold>& folds) {
    std::ranges::sort(folds, [](const Fold& a, const Fold& b) {
        return a.first_line != b.first_line ? a.first_line < b.first_line : a.last_line > b.last_line;
    });
    std::vector<Fold> out;
    std::vector<int> open; // where the folds around this one end
    for (Fold fold : folds) {
        if (!out.empty() && out.back().first_line == fold.first_line) continue;
        while (!open.empty() && open.back() < fold.first_line) open.pop_back();
        if (!open.empty()) fold.last_line = std::min(fold.last_line, open.back());
        if (fold.last_line <= fold.first_line) continue;
        open.push_back(fold.last_line);
        out.push_back(fold);
    }
    folds = std::move(out);
}

} // namespace guoi::syntax
