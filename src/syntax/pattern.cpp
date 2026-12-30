#include "syntax/pattern.hpp"

#include "syntax/pattern_reader.hpp"

#include <utility>

namespace guoi::syntax {

// Turns what the readers understood into a list of orders for fits().
class PatternWriter {
public:
    static std::optional<Pattern> write(const std::optional<PatternPart>& part) {
        if (!part) return std::nullopt;
        PatternWriter writer;
        writer.add(*part);
        writer.order(Pattern::Step::done);
        // A pattern such as (a{99}){99} would be small to write and huge to run.
        if (writer.m_out.m_orders.size() > kMostOrders) return std::nullopt;
        return std::move(writer.m_out);
    }

private:
    static constexpr std::size_t kMostOrders = 20'000;

    int order(Pattern::Step step, int to = 0, int other = 0) {
        m_out.m_orders.push_back({step, to, other});
        return here() - 1;
    }
    [[nodiscard]] int here() const { return static_cast<int>(m_out.m_orders.size()); }
    Pattern::Order& at(int index) { return m_out.m_orders[static_cast<std::size_t>(index)]; }

    void add(const PatternPart& part) {
        if (m_out.m_orders.size() > kMostOrders) return;
        switch (part.kind) {
        case PatternPart::Kind::byte:
            m_out.m_sets.push_back(part.bytes);
            order(Pattern::Step::byte, static_cast<int>(m_out.m_sets.size()) - 1);
            break;
        case PatternPart::Kind::sequence:
            for (const PatternPart& inner : part.parts) add(inner);
            break;
        case PatternPart::Kind::choice: add_choice(part); break;
        case PatternPart::Kind::repeat: add_repeat(part); break;
        case PatternPart::Kind::start: order(Pattern::Step::start); break;
        case PatternPart::Kind::end: order(Pattern::Step::end); break;
        case PatternPart::Kind::edge: order(Pattern::Step::edge); break;
        case PatternPart::Kind::no_edge: order(Pattern::Step::no_edge); break;
        }
    }

    void add_choice(const PatternPart& part) {
        std::vector<int> exits;
        for (std::size_t i = 0; i + 1 < part.parts.size(); ++i) {
            const int split = order(Pattern::Step::split, here() + 1);
            add(part.parts[i]);
            exits.push_back(order(Pattern::Step::jump));
            at(split).other = here();
        }
        add(part.parts.back());
        for (const int exit : exits) at(exit).to = here();
    }

    void add_repeat(const PatternPart& part) {
        for (int i = 0; i < part.least; ++i) add(part.parts.front());
        if (part.most < 0) {
            const int split = order(Pattern::Step::split, here() + 1);
            add(part.parts.front());
            order(Pattern::Step::jump, split);
            at(split).other = here();
            return;
        }
        std::vector<int> splits;
        for (int i = part.least; i < part.most; ++i) {
            splits.push_back(order(Pattern::Step::split, here() + 1));
            add(part.parts.front());
        }
        for (const int split : splits) at(split).other = here();
    }

    Pattern m_out;
};

std::optional<Pattern> Pattern::regular(std::string_view source) { return PatternWriter::write(read_regular(source)); }
std::optional<Pattern> Pattern::lua(std::string_view source) { return PatternWriter::write(read_lua(source)); }

namespace {

bool word_byte(char byte) {
    const auto c = static_cast<unsigned char>(byte);
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c >= 0x80;
}

// All places in the orders the text so far can lead to.
struct Places {
    std::vector<int> bytes; // orders waiting for the next byte
    std::vector<int> seen;  // the round in which an order was last visited
    std::vector<int> open;
    int round = 0;
};

// How far a text is read.
struct Reached {
    std::string_view text;
    std::size_t at;
};

// Follows everything that needs no byte. True when the pattern is complete.
bool follow(const std::vector<Pattern::Order>& orders, const Reached& reached, int from, Places& places) {
    using Step = Pattern::Step;
    const auto& [text, at] = reached;
    const bool before = at > 0 && word_byte(text[at - 1]);
    const bool after = at < text.size() && word_byte(text[at]);
    places.open.assign(1, from);
    while (!places.open.empty()) {
        const int index = places.open.back();
        places.open.pop_back();
        int& seen = places.seen[static_cast<std::size_t>(index)];
        if (seen == places.round) continue;
        seen = places.round;
        const Pattern::Order& order = orders[static_cast<std::size_t>(index)];
        bool on = false;
        switch (order.step) {
        case Step::done: return true;
        case Step::byte: places.bytes.push_back(index); break;
        case Step::jump: places.open.push_back(order.to); break;
        case Step::split:
            places.open.push_back(order.other);
            places.open.push_back(order.to);
            break;
        case Step::start: on = at == 0; break;
        case Step::end: on = at == text.size(); break;
        case Step::edge: on = before != after; break;
        case Step::no_edge: on = before == after; break;
        }
        if (on) places.open.push_back(index + 1);
    }
    return false;
}

} // namespace

bool Pattern::fits(std::string_view text) const {
    // Kept between calls: one screen of code asks some thousand times.
    thread_local Places places;
    thread_local std::vector<int> now;
    places.seen.assign(m_orders.size(), 0);
    places.bytes.clear();
    places.round = 1;
    const bool from_start = m_orders.front().step == Step::start;
    if (follow(m_orders, {text, 0}, 0, places)) return true;
    for (std::size_t at = 0; at < text.size(); ++at) {
        if (places.bytes.empty() && from_start) return false;
        now.swap(places.bytes);
        places.bytes.clear();
        ++places.round;
        const auto byte = static_cast<unsigned char>(text[at]);
        for (const int index : now) {
            const Order& order = m_orders[static_cast<std::size_t>(index)];
            if (!m_sets[static_cast<std::size_t>(order.to)][byte]) continue;
            if (follow(m_orders, {text, at + 1}, index + 1, places)) return true;
        }
        if (!from_start && follow(m_orders, {text, at + 1}, 0, places)) return true;
    }
    return false;
}

} // namespace guoi::syntax
