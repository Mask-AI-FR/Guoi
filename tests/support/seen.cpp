#include "support/seen.hpp"

namespace guoi::test {

namespace {

using bamboo::Frame;
using bamboo::Node;
using bamboo::NodeId;

bool cuts(const Node& node) { return node.style.clip || node.style.scroll.enabled; }

std::string words_of(const Node& node) {
    if (node.runs.empty()) return node.text;
    std::string out;
    for (const bamboo::TextRun& run : node.runs) out += run.text;
    return out;
}

bamboo::Rect common_part(const bamboo::Rect& a, const bamboo::Rect& b) {
    const float left = std::max(a.x, b.x);
    const float top = std::max(a.y, b.y);
    return {left, top, std::min(a.x + a.w, b.x + b.w) - left, std::min(a.y + a.h, b.y + b.h) - top};
}

void collect(const Frame& frame, NodeId id, bamboo::Rect open, std::vector<SeenText>& out) {
    const Node& node = frame.node(id);
    if (node.style.opacity <= 0) return;
    const std::string words = words_of(node);
    const bamboo::Rect part = common_part(node.rect, open);
    if (!words.empty() && part.w > 0 && part.h > 0) out.push_back({id, words});
    if (cuts(node)) open = part;
    if (cuts(node) && (open.w <= 0 || open.h <= 0)) return;
    for (const NodeId child : node.children) collect(frame, child, open, out);
}

struct Best {
    NodeId id = bamboo::kInvalidNode;
    int layer = -1;
};

// Later ones are drawn over earlier ones of the same layer.
void look_for(const Frame& frame, NodeId id, int layer, std::pair<float, float> point, Best& best) {
    const Node& node = frame.node(id);
    if (node.pointer_events_none) return;
    layer = std::max(layer, node.style.index);
    const bool inside = node.rect.contains(point.first, point.second);
    if (inside && layer >= best.layer) best = {id, layer};
    if (cuts(node) && !inside) return;
    for (const NodeId child : node.children) look_for(frame, child, layer, point, best);
}

} // namespace

std::vector<SeenText> seen_texts(const Frame& frame) {
    std::vector<SeenText> out;
    if (frame.root() != bamboo::kInvalidNode) collect(frame, frame.root(), frame.viewport(), out);
    return out;
}

NodeId element_at(const Frame& frame, float x, float y) {
    Best best;
    if (frame.root() != bamboo::kInvalidNode) look_for(frame, frame.root(), 0, {x, y}, best);
    return best.id;
}

NodeId element_named(const Frame& frame, std::string_view key) {
    if (key.empty()) return bamboo::kInvalidNode;
    for (NodeId id = 0; id < frame.node_count(); ++id) {
        if (frame.node(id).key == key) return id;
    }
    return bamboo::kInvalidNode;
}

} // namespace guoi::test
