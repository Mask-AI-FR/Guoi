#include "syntax/embedded.hpp"

#include "syntax/regions.hpp"
#include "syntax/scanner.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace guoi::syntax {

namespace {

constexpr std::size_t kSmall = 4096;
// A page with a script with a page in it is real. More than that is a text
// that quotes itself, which would never end.
constexpr int kDeepest = 3;

std::uint32_t moved(std::uint32_t at, const TSInputEdit& edit) {
    if (at >= edit.old_end_byte) return at - edit.old_end_byte + edit.new_end_byte;
    return std::min(at, edit.start_byte);
}

bool same_place(const Region& a, const Region& b) {
    return std::ranges::equal(a.ranges, b.ranges, [](const TSRange& x, const TSRange& y) {
        return x.start_byte == y.start_byte && x.end_byte == y.end_byte;
    });
}

} // namespace

std::size_t Region::size() const {
    std::size_t out = 0;
    for (const TSRange& range : ranges) out += range.end_byte - range.start_byte;
    return out;
}

Lines Region::lines() const {
    return {static_cast<int>(ranges.front().start_point.row), static_cast<int>(ranges.back().end_point.row) + 1};
}

void Embedded::forget() {
    m_kept.clear();
    m_given_up.clear();
}

void Embedded::follow(const TSInputEdit& edit) {
    for (Kept& kept : m_kept) {
        kept.touched = kept.touched || (edit.start_byte <= kept.region.end() && edit.old_end_byte >= kept.region.start());
        ts_tree_edit(kept.tree.get(), &edit);
        for (TSRange& range : kept.region.ranges) {
            range.start_byte = moved(range.start_byte, edit);
            range.end_byte = moved(range.end_byte, edit);
        }
    }
}

Embedded::Kept* Embedded::kept(const Region& region) {
    const auto found = std::ranges::find_if(m_kept, [&](const Kept& kept) {
        return kept.region.grammar == region.grammar && kept.region.start() == region.start();
    });
    return found == m_kept.end() ? nullptr : &*found;
}

Tree Embedded::read(const Region& region, const text::Text& text, const TSTree* old) {
    if (m_given_up.contains(region.grammar.get())) return nullptr;
    Parser& parser = m_parsers[region.grammar.get()];
    if (!parser) parser = new_parser(region.grammar->language);
    // Refused when the pieces are not in order. Then this part stays as the
    // outer language painted it.
    const auto count = static_cast<std::uint32_t>(region.ranges.size());
    if (!ts_parser_set_included_ranges(parser.get(), region.ranges.data(), count)) return nullptr;
    Tree tree = parse(parser.get(), text, old, after_work(kPatience));
    if (!tree) {
        // The same words would take as long at every key. This part stays as
        // the outer language painted it.
        m_given_up.insert(region.grammar.get());
        ts_parser_reset(parser.get());
    }
    return tree;
}

void Embedded::update(const Layer& file, LineSet& changed) {
    LineSet more;
    update_parts(file, changed, more);
    const std::vector<Region> whole = whole_regions(file);
    for (const Region& region : whole) {
        update_one(region, file.text, more);
        // A page around code can hold a script, like any other page.
        const Kept* const page = kept(region);
        if (page) update_parts({*region.grammar, page->tree.get(), file.text, &region.ranges}, changed, more);
    }
    // Changed and not found again: that part of the file is no more. A page
    // around code can also end by a change outside of it.
    std::erase_if(m_kept, [&](const Kept& kept) {
        const bool found = std::ranges::any_of(whole, [&](const Region& region) {
            return region.grammar == kept.region.grammar && region.start() == kept.region.start();
        });
        const bool gone = kept.touched || (kept.region.is_whole && !found);
        if (gone) more.add({file.text.position(kept.region.start()).line, file.text.position(kept.region.end()).line + 1});
        return gone;
    });
    changed.add(more);
}

void Embedded::update_parts(const Layer& layer, const LineSet& changed, LineSet& more) {
    for (const Lines& part : changed.parts()) {
        const auto from = static_cast<std::uint32_t>(layer.text.line_start(part.first));
        const auto to = static_cast<std::uint32_t>(layer.text.line_end(part.last - 1));
        for (const Region& region : regions(layer, from, to)) update_one(region, layer.text, more);
    }
}

void Embedded::update_one(const Region& region, const text::Text& text, LineSet& changed) {
    const bool is_small = !region.grammar || (region.size() <= kSmall && !region.is_whole);
    if (is_small) {
        changed.add(region.lines());
        return;
    }
    Kept* const known = kept(region);
    if (!known) {
        if (Tree tree = read(region, text, nullptr)) m_kept.push_back({region, std::move(tree)});
        changed.add(region.lines());
        return;
    }
    if (!known->touched && same_place(known->region, region)) return;
    Tree next = read(region, text, known->tree.get());
    if (!next) return; // stays marked as touched, so update() drops it
    const Tree old = std::exchange(known->tree, std::move(next));
    known->region = region;
    known->touched = false;
    std::uint32_t count = 0;
    TSRange* const ranges = ts_tree_get_changed_ranges(old.get(), known->tree.get(), &count);
    for (std::uint32_t i = 0; i < count; ++i) {
        changed.add({static_cast<int>(ranges[i].start_point.row), static_cast<int>(ranges[i].end_point.row) + 1});
    }
    std::free(ranges);
}

std::vector<Layer> Embedded::pages(const text::Text& text) const {
    std::vector<Layer> out;
    for (const Kept& kept : m_kept) {
        if (kept.region.is_whole) out.push_back({*kept.region.grammar, kept.tree.get(), text, &kept.region.ranges});
    }
    return out;
}

void Embedded::paint(Painter& painter, const Layer& file) {
    for (const Layer& page : pages(file.text)) {
        painter.add(page.grammar, ts_tree_root_node(page.tree), page.ranges);
        paint_parts(painter, page, 1);
    }
    paint_parts(painter, file, 0);
}

void Embedded::paint_parts(Painter& painter, const Layer& layer, int depth) {
    if (depth == kDeepest) return;
    const auto from = static_cast<std::uint32_t>(painter.from());
    const auto to = static_cast<std::uint32_t>(painter.to());
    for (const Region& region : regions(layer, from, to)) {
        if (region.end() <= from || region.start() >= to) continue;
        if (region.simple) {
            painter.clear(region.ranges);
            painter.add(scan(*region.simple, layer.text, painter.lines(), region.ranges));
        }
        if (!region.grammar) continue;
        const Kept* const known = kept(region);
        const Tree fresh = known ? nullptr : read(region, layer.text, nullptr);
        const TSTree* const inner = known ? known->tree.get() : fresh.get();
        if (!inner) continue;
        // "This is a text", said the outer language. Now it is more than that.
        // Prose stays one, and words in a heading the heading.
        if (!region.grammar->is_prose) painter.clear(region.ranges);
        painter.add(*region.grammar, ts_tree_root_node(inner), &region.ranges);
        paint_parts(painter, {*region.grammar, inner, layer.text, &region.ranges}, depth + 1);
    }
}

Embedded::Reading Embedded::read_at(const Layer& layer, TSNode node) {
    const std::uint32_t from = ts_node_start_byte(node);
    const std::uint32_t to = ts_node_end_byte(node);
    for (const Region& region : regions(layer, from, to)) {
        if (!region.grammar || region.start() < from || region.end() > to) continue;
        const Kept* const known = kept(region);
        return {region.grammar, known ? Tree(ts_tree_copy(known->tree.get())) : read(region, layer.text, nullptr)};
    }
    return {};
}

} // namespace guoi::syntax
