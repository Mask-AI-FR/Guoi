#include "support/seen.hpp"

#include <algorithm>

// What bamboui finds under the pointer. Its header is not handed out.
namespace bamboo::input {
NodeId hit_test(const Frame& frame, float x, float y);
NodeId text_at(const Frame& frame, float x, float y);
NodeId clickable_at(const Frame& frame, float x, float y);
Cursor resolve_cursor(const Frame& frame, NodeId hit, Cursor automatic);
} // namespace bamboo::input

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

struct Search {
    const Frame& frame;
    float x;
    float y;
    NodeId best = bamboo::kInvalidNode;
    int best_layer = -1;
};

// Later ones are drawn over earlier ones of the same layer.
void look_in(Search& search, NodeId id, int layer) {
    const Node& node = search.frame.node(id);
    if (node.pointer_events_none) return;
    layer = std::max(layer, node.style.index);
    const bool inside = node.rect.contains(search.x, search.y);
    if (inside && layer >= search.best_layer) {
        search.best = id;
        search.best_layer = layer;
    }
    if (cuts(node) && !inside) return;
    for (const NodeId child : node.children) look_in(search, child, layer);
}

} // namespace

std::vector<SeenText> seen_texts(const Frame& frame) {
    std::vector<SeenText> out;
    if (frame.root() != bamboo::kInvalidNode) collect(frame, frame.root(), frame.viewport(), out);
    return out;
}

NodeId element_at(const Frame& frame, float x, float y) {
    Search search{frame, x, y};
    if (frame.root() != bamboo::kInvalidNode) look_in(search, frame.root(), 0);
    return search.best;
}

// The order is the one of update_cursor() in bamboui, which needs a real window. The
// first line is the surprise in it: all of an area with a keyboard counts as text.
bamboo::Cursor mouse_icon_at(const Frame& frame, float x, float y) {
    using bamboo::Cursor;
    const NodeId hit = bamboo::input::hit_test(frame, x, y);
    bool has_keyboard = false;
    for (NodeId id = hit; id != bamboo::kInvalidNode; id = frame.node(id).parent) has_keyboard = has_keyboard || frame.node(id).focusable;
    const NodeId text = bamboo::input::text_at(frame, x, y);
    const bool is_text = text != bamboo::kInvalidNode && (frame.node(text).editable || !frame.node(text).has_hover_style);
    const bool is_field = is_text && frame.node(text).editable;
    const bool is_button = bamboo::input::clickable_at(frame, x, y) != bamboo::kInvalidNode;
    const Cursor by_itself = has_keyboard || is_field ? Cursor::IBeam : is_button ? Cursor::Hand : is_text ? Cursor::IBeam : Cursor::Arrow;
    return bamboo::input::resolve_cursor(frame, hit, by_itself);
}

NodeId element_named(const Frame& frame, std::string_view key) {
    if (key.empty()) return bamboo::kInvalidNode;
    for (NodeId id = 0; id < frame.node_count(); ++id) {
        if (frame.node(id).key == key) return id;
    }
    return bamboo::kInvalidNode;
}

bool painted_in(const Frame& frame, std::string_view words, bamboo::Color colour) {
    const std::vector<SeenText> texts = seen_texts(frame);
    const auto text = std::ranges::find(texts, words, &SeenText::words);
    if (text == texts.end()) return false;
    for (NodeId id = text->id; id != bamboo::kInvalidNode; id = frame.node(id).parent) {
        if (frame.node(id).style.opacity < 1) return false;
    }
    const bamboo::Color own = frame.node(text->id).style.text_color;
    return own.r == colour.r && own.g == colour.g && own.b == colour.b && own.a == colour.a;
}

} // namespace guoi::test
