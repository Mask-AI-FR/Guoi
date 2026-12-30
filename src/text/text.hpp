// The text of a file, as a value: copying it is free, and a copy never changes.
// That is what lets colours, search and language servers read a file on another
// thread while somebody types in it.
#pragma once

#include <compare>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace guoi::text {

// A place in the text. Both numbers start at 0; the column counts bytes.
struct Position {
    int line = 0;
    int column = 0;
    friend auto operator<=>(const Position&, const Position&) = default;
};

struct Range {
    Position start;
    Position end;
    [[nodiscard]] bool empty() const { return start == end; }
    friend bool operator==(const Range&, const Range&) = default;
};

// One replacement that has not happened yet, in bytes.
struct Edit {
    std::size_t at = 0;
    std::size_t removed = 0;
    std::string inserted;
};

// One replacement that happened. `old_end` is where the removed text ended
// before it, `new_end` where the inserted text ends after it.
struct Change {
    std::size_t at = 0;
    std::size_t removed = 0;
    std::size_t added = 0;
    Position start;
    Position old_end;
    Position new_end;
};

// Always valid UTF-8 with '\n' between lines (see encoding.hpp).
class Text {
public:
    Text() = default;
    explicit Text(std::string_view bytes);

    [[nodiscard]] std::size_t size() const;
    // At least 1: an empty text has one empty line.
    [[nodiscard]] int line_count() const;

    // One line without its line break. Empty outside the text.
    [[nodiscard]] std::string line(int number) const;
    [[nodiscard]] std::size_t line_start(int number) const;
    [[nodiscard]] std::size_t line_end(int number) const;
    [[nodiscard]] int line_at(std::size_t offset) const;

    // Both clamp to the text, so an old position never points outside it.
    [[nodiscard]] Position position(std::size_t offset) const;
    [[nodiscard]] std::size_t offset(Position position) const;

    [[nodiscard]] std::string slice(std::size_t from, std::size_t to) const;
    [[nodiscard]] std::string str() const { return slice(0, size()); }

    // The bytes from `offset` to the end of the block that holds it. Empty at
    // the end of the text. A block never cuts a character in two.
    [[nodiscard]] std::string_view block_at(std::size_t offset) const;
    // Calls `visit` with every block between two offsets, in order.
    void each_block(std::size_t from, std::size_t to,
                    const std::function<void(std::string_view)>& visit) const;

    [[nodiscard]] Text replace(std::size_t at, std::size_t removed, std::string_view inserted) const;
    // Same, and says what changed in every form a listener may need.
    [[nodiscard]] std::pair<Text, Change> apply(const Edit& edit) const;

    // True when both are the same copy. Two equal texts typed separately are not.
    [[nodiscard]] bool same_copy(const Text& other) const { return m_root == other.m_root; }

    struct Node;

private:
    explicit Text(std::shared_ptr<const Node> root) : m_root(std::move(root)) {}
    std::shared_ptr<const Node> m_root;
};

} // namespace guoi::text
