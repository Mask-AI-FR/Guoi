#include "text/text.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace guoi::text {

// A balanced tree with the bytes in its leaves. A change makes new nodes along
// one path and shares all the others, so old copies stay valid and cheap.
struct Text::Node {
    std::shared_ptr<const Node> left;
    std::shared_ptr<const Node> right;
    std::string bytes; // only in a leaf
    std::size_t size = 0;
    int breaks = 0;
    int height = 1;
    [[nodiscard]] bool leaf() const { return !left; }
};

namespace {

using NodePtr = std::shared_ptr<const Text::Node>;

constexpr std::size_t kLeafSize = 2048;

int count_breaks(std::string_view bytes) {
    return static_cast<int>(std::count(bytes.begin(), bytes.end(), '\n'));
}

NodePtr make_leaf(std::string bytes) {
    if (bytes.empty()) return nullptr;
    auto node = std::make_shared<Text::Node>();
    node->size = bytes.size();
    node->breaks = count_breaks(bytes);
    node->bytes = std::move(bytes);
    return node;
}

NodePtr make_branch(NodePtr left, NodePtr right) {
    auto node = std::make_shared<Text::Node>();
    node->size = left->size + right->size;
    node->breaks = left->breaks + right->breaks;
    node->height = std::max(left->height, right->height) + 1;
    node->left = std::move(left);
    node->right = std::move(right);
    return node;
}

// Joins two trees whose heights differ by at most 2, turning the taller one
// when needed so that no path gets more than one step longer than another.
NodePtr balance(const NodePtr& left, const NodePtr& right) {
    if (left->height > right->height + 1) {
        if (left->right->height > left->left->height) {
            return make_branch(make_branch(left->left, left->right->left),
                               make_branch(left->right->right, right));
        }
        return make_branch(left->left, make_branch(left->right, right));
    }
    if (right->height > left->height + 1) {
        if (right->left->height > right->right->height) {
            return make_branch(make_branch(left, right->left->left),
                               make_branch(right->left->right, right->right));
        }
        return make_branch(make_branch(left, right->left), right->right);
    }
    return make_branch(left, right);
}

// A small leaf next to a branch melts into its neighbour; without this,
// typing in one place would leave a trail of tiny leaves.
bool melts(const NodePtr& leaf, const NodePtr& branch) { return leaf->leaf() && !branch->leaf() && leaf->size < kLeafSize / 4; }

NodePtr join(const NodePtr& left, const NodePtr& right) {
    if (!left) return right;
    if (!right) return left;
    if (left->leaf() && right->leaf() && left->size + right->size <= kLeafSize) {
        return make_leaf(left->bytes + right->bytes);
    }
    if (left->height > right->height + 1) return balance(left->left, join(left->right, right));
    if (right->height > left->height + 1) return balance(join(left, right->left), right->right);
    if (melts(right, left)) return balance(left->left, join(left->right, right));
    if (melts(left, right)) return balance(join(left, right->left), right->right);
    return make_branch(left, right);
}

std::pair<NodePtr, NodePtr> split(const NodePtr& node, std::size_t at) {
    if (!node || at == 0) return {nullptr, node};
    if (at >= node->size) return {node, nullptr};
    if (node->leaf()) return {make_leaf(node->bytes.substr(0, at)), make_leaf(node->bytes.substr(at))};
    if (at < node->left->size) {
        auto [first, second] = split(node->left, at);
        return {first, join(second, node->right)};
    }
    auto [first, second] = split(node->right, at - node->left->size);
    return {join(node->left, first), second};
}

bool continues_character(char byte) { return (static_cast<unsigned char>(byte) & 0xC0) == 0x80; }

NodePtr build(std::string_view bytes) {
    std::vector<NodePtr> level;
    while (!bytes.empty()) {
        std::size_t take = std::min(kLeafSize, bytes.size());
        while (take < bytes.size() && take > 0 && continues_character(bytes[take])) --take;
        if (take == 0) take = std::min(kLeafSize, bytes.size());
        level.push_back(make_leaf(std::string(bytes.substr(0, take))));
        bytes.remove_prefix(take);
    }
    while (level.size() > 1) {
        std::vector<NodePtr> above;
        above.reserve(level.size() / 2 + 1);
        for (std::size_t i = 0; i + 1 < level.size(); i += 2) above.push_back(join(level[i], level[i + 1]));
        if (level.size() % 2 == 1) above.push_back(level.back());
        level = std::move(above);
    }
    return level.empty() ? nullptr : level.front();
}

// Offset just after line break number `count` (1 = the first one).
std::size_t after_break(const Text::Node* node, int count) {
    std::size_t before = 0;
    while (!node->leaf()) {
        if (count <= node->left->breaks) {
            node = node->left.get();
        } else {
            count -= node->left->breaks;
            before += node->left->size;
            node = node->right.get();
        }
    }
    const char* data = node->bytes.data();
    std::size_t at = 0;
    for (; count > 0; --count) {
        const void* found = std::memchr(data + at, '\n', node->bytes.size() - at);
        at = static_cast<std::size_t>(static_cast<const char*>(found) - data) + 1;
    }
    return before + at;
}

// The leaf that holds `offset`, and where that leaf starts.
std::pair<const Text::Node*, std::size_t> leaf_at(const Text::Node* node, std::size_t offset) {
    std::size_t before = 0;
    while (!node->leaf()) {
        if (offset - before < node->left->size) {
            node = node->left.get();
        } else {
            before += node->left->size;
            node = node->right.get();
        }
    }
    return {node, before};
}

void visit_blocks(const Text::Node* node, std::size_t from, std::size_t to,
                  const std::function<void(std::string_view)>& visit) {
    if (from >= to) return;
    if (node->leaf()) {
        visit(std::string_view(node->bytes).substr(from, to - from));
        return;
    }
    const std::size_t middle = node->left->size;
    if (from < middle) visit_blocks(node->left.get(), from, std::min(to, middle), visit);
    if (to > middle) visit_blocks(node->right.get(), from > middle ? from - middle : 0, to - middle, visit);
}

} // namespace

Text::Text(std::string_view bytes) : m_root(build(bytes)) {}

std::size_t Text::size() const { return m_root ? m_root->size : 0; }

int Text::line_count() const { return m_root ? m_root->breaks + 1 : 1; }

std::size_t Text::line_start(int number) const {
    if (!m_root || number <= 0) return 0;
    if (number > m_root->breaks) return size();
    return after_break(m_root.get(), number);
}

std::size_t Text::line_end(int number) const {
    if (!m_root || number < 0) return 0;
    if (number >= m_root->breaks) return size();
    return after_break(m_root.get(), number + 1) - 1;
}

std::string Text::line(int number) const {
    if (number < 0 || number >= line_count()) return {};
    return slice(line_start(number), line_end(number));
}

int Text::line_at(std::size_t offset) const {
    if (!m_root) return 0;
    offset = std::min(offset, size());
    if (offset == size()) return m_root->breaks;
    const Node* node = m_root.get();
    int breaks = 0;
    while (!node->leaf()) {
        if (offset < node->left->size) {
            node = node->left.get();
        } else {
            offset -= node->left->size;
            breaks += node->left->breaks;
            node = node->right.get();
        }
    }
    return breaks + count_breaks(std::string_view(node->bytes).substr(0, offset));
}

Position Text::position(std::size_t offset) const {
    offset = std::min(offset, size());
    const int line = line_at(offset);
    return {line, static_cast<int>(offset - line_start(line))};
}

std::size_t Text::offset(Position position) const {
    if (position.line < 0) return 0;
    if (position.line >= line_count()) return size();
    const std::size_t start = line_start(position.line);
    const std::size_t end = line_end(position.line);
    std::size_t at = std::min(start + static_cast<std::size_t>(std::max(position.column, 0)), end);
    // A column from outside may point into a letter of several bytes: it means its start.
    while (at > start && at < end && (static_cast<unsigned char>(block_at(at).front()) & 0xC0) == 0x80) --at;
    return at;
}

std::string Text::slice(std::size_t from, std::size_t to) const {
    std::string out;
    to = std::min(to, size());
    if (from >= to) return out;
    out.reserve(to - from);
    visit_blocks(m_root.get(), from, to, [&out](std::string_view block) { out.append(block); });
    return out;
}

std::string_view Text::block_at(std::size_t offset) const {
    if (offset >= size()) return {};
    const auto [leaf, start] = leaf_at(m_root.get(), offset);
    return std::string_view(leaf->bytes).substr(offset - start);
}

void Text::each_block(std::size_t from, std::size_t to,
                      const std::function<void(std::string_view)>& visit) const {
    to = std::min(to, size());
    if (from < to) visit_blocks(m_root.get(), from, to, visit);
}

Text Text::replace(std::size_t at, std::size_t removed, std::string_view inserted) const {
    at = std::min(at, size());
    removed = std::min(removed, size() - at);
    auto [before, rest] = split(m_root, at);
    auto [gone, after] = split(rest, removed);
    return Text(join(join(before, build(inserted)), after));
}

std::pair<Text, Change> Text::apply(const Edit& edit) const {
    Change change;
    change.at = std::min(edit.at, size());
    change.removed = std::min(edit.removed, size() - change.at);
    change.added = edit.inserted.size();
    change.start = position(change.at);
    change.old_end = position(change.at + change.removed);
    Text after = replace(change.at, change.removed, edit.inserted);
    change.new_end = after.position(change.at + change.added);
    return {std::move(after), change};
}

} // namespace guoi::text
