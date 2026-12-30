// Questions about a tree, such as "every call, and the name in it", written in
// the .scm files that come with the parsers. tree-sitter finds the places; the
// extra conditions about the words there are ours to check.
#pragma once

#include "syntax/pattern.hpp"
#include "syntax/tree.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::syntax {

class Query {
public:
    Query() = default;
    // Never fails: a pattern the parser does not understand is left out and the
    // others stay, because the files and the parsers are not always of one age.
    // `theirs` came with the parser, `ours` corrects it.
    Query(const TSLanguage* language, std::string_view theirs, std::string_view ours = {});

    [[nodiscard]] explicit operator bool() const { return m_query != nullptr; }
    [[nodiscard]] const TSQuery* get() const { return m_query.get(); }
    [[nodiscard]] const std::vector<std::string>& names() const { return m_names; }
    [[nodiscard]] const std::vector<std::string>& left_out() const { return m_left_out; }

    [[nodiscard]] bool is_ours(std::uint32_t pattern) const { return pattern >= m_first_of_ours; }

    // Whether the words and what is around them fit too.
    [[nodiscard]] bool holds(const TSQueryMatch& match, NodeText& text, Surroundings& around) const;
    // What `#set!` says about a pattern. Nothing when it says nothing.
    [[nodiscard]] std::optional<std::string_view> setting(std::uint32_t pattern, std::string_view name) const;
    // `#offset!`: lines and columns to add to the start and to the end.
    struct Offset {
        int start_line = 0;
        int start_column = 0;
        int end_line = 0;
        int end_column = 0;
    };
    [[nodiscard]] std::optional<Offset> offset(std::uint32_t pattern) const;

private:
    struct Condition {
        enum class Kind { one_of, same_as, fits, inside, directly_inside };
        Kind kind = Kind::one_of;
        bool is_not = false;
        bool any = false; // one of several nodes is enough
        std::uint32_t capture = 0;
        std::uint32_t other = 0;
        std::vector<std::string> words; // sorted
        std::optional<Pattern> pattern;
    };
    struct Extras {
        std::vector<Condition> conditions;
        std::vector<std::pair<std::string, std::string>> settings;
        std::optional<Offset> offset;
    };

    using Step = TSQueryPredicateStep;
    void read_extras(std::uint32_t pattern);
    void read_one(Extras& extras, const Step* steps, std::size_t count);
    void read_offset(Extras& extras, const Step* steps, std::size_t count);
    [[nodiscard]] std::optional<Condition> condition(std::string_view name, const Step* steps, std::size_t count) const;
    [[nodiscard]] static std::optional<Condition::Kind> kind_of(std::string_view name);
    static std::string_view take_beginnings(std::string_view name, Condition& out);
    static void take_pattern(const std::string& source, bool is_lua, Condition& out);
    [[nodiscard]] std::string word(const Step& step) const;
    [[nodiscard]] bool holds(const Condition& condition, const TSQueryMatch& match, NodeText& text, Surroundings& around) const;
    [[nodiscard]] static bool node_fits(const Condition& condition, TSNode node, NodeText& text, Surroundings& around);

    std::unique_ptr<TSQuery, Deleter> m_query;
    std::vector<std::string> m_names;
    std::vector<std::string> m_left_out;
    std::vector<Extras> m_extras; // one per pattern
    std::uint32_t m_first_of_ours = 0;
};

} // namespace guoi::syntax
