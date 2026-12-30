#include "syntax/reader.hpp"

#include "syntax/definitions.hpp"
#include "syntax/folds.hpp"
#include "syntax/scanner.hpp"
#include "syntax/symbols.hpp"
#include "syntax/unread.hpp"

#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <string_view>

namespace guoi::syntax {

namespace {

// The tree of a file takes about ten times the memory of the file. Bigger ones
// are data, not something people write, and get simple colours.
constexpr std::size_t kLargestText = 16u << 20;
// Slots are looked for in the whole file after every edit. A bigger file is
// the result of a template, not one.
constexpr std::size_t kLargestTemplate = 1u << 20;

// A line that is not finished yet can send a parser on a detour for seconds. So
// after it took too long, it gets another chance after so many edits, and after
// twice as many each time that was in vain.
constexpr int kFirstWait = 50;

// Parsers take a zero byte for the end of the text. Some then never come back.
bool holds_zero(const text::Text& text) {
    for (std::size_t at = 0; at < text.size();) {
        const std::string_view block = text.block_at(at);
        if (block.find('\0') != std::string_view::npos) return true;
        at += block.size();
    }
    return false;
}

// Between the tags of a page stand sentences, and "for" is no keyword there.
bool holds_sentences(const Grammar& grammar, const Language& language) {
    return grammar.is_prose || language.block_open == "<!--";
}

} // namespace

void Reader::forget() {
    m_tree = nullptr;
    m_stopped = false;
    m_is_read = false;
    m_slots.clear();
    m_embedded.forget();
    m_changed.clear();
    m_changed.add({0, 1});
    if (m_parser) ts_parser_reset(m_parser.get());
}

void Reader::follow(const std::vector<text::Change>& changes) {
    m_is_read = m_is_read && changes.empty();
    m_wait = std::max(0, m_wait - static_cast<int>(changes.size()));
    for (const text::Change& change : changes) {
        m_changed.move(change);
        m_changed.add({change.start.line, change.new_end.line + 1});
        if (!m_tree) continue;
        const TSInputEdit edit = edit_of(change);
        ts_tree_edit(m_tree.get(), &edit);
        m_embedded.follow(edit);
    }
}

void Reader::load() {
    if (m_loaded || m_wait > 0 || m_language.parser.empty()) return;
    m_loaded = true;
    m_grammar = grammar(m_language.parser);
    if (m_grammar) m_parser = new_parser(m_grammar->language);
}

bool Reader::read(const text::Text& text, const Pause& pause) {
    // Somebody looks at other lines or stopped typing. A parser goes through
    // the broken parts of a file each time it is asked, and that can be seconds.
    if (m_is_read) return true;
    load();
    const text::Text before = std::exchange(m_text, text);
    if (!m_stopped && m_language.slots) find_slots(before.size());
    if (!m_grammar || text.size() > kLargestText || holds_zero(text)) {
        m_tree = nullptr;
        // Without a tree nobody can say how far a change reaches: a comment
        // that opens here may go on to the end, and a slot that closes here
        // began further up.
        if (!m_changed.empty()) m_changed.add({m_language.slots ? 0 : m_changed.parts().front().first, text.line_count()});
        m_is_read = true;
        return true;
    }
    Tree next = parse(m_parser.get(), text, m_tree.get(), pause);
    m_stopped = !next;
    if (!next) return false;
    const Tree old = std::exchange(m_tree, std::move(next));
    compare(old.get());
    m_embedded.update(file(), m_changed);
    m_is_read = true;
    return true;
}

void Reader::find_slots(std::size_t size_before) {
    const std::vector<Slot> before = std::exchange(m_slots, {});
    const bool is_page = m_language.parser == "html";
    if (m_text.size() <= kLargestTemplate) m_slots = is_page ? slots_of_page(m_text.str()) : slots(m_text.str());
    m_between = between(m_slots, m_text);
    // Without ranges it sees everything again. They are in order, so none are refused.
    if (m_parser) ts_parser_set_included_ranges(m_parser.get(), m_between.data(), static_cast<std::uint32_t>(m_between.size()));
    compare_slots(before, size_before);
}

namespace {

// The slots of a text, and how long the text is.
struct SlotsOf {
    const std::vector<Slot>& all;
    std::size_t size;
};

// How many at the end are the same in both: as far from the end of the text. In
// front of `from` in the new one nobody looks.
std::ptrdiff_t same_at_end(const SlotsOf& before, const SlotsOf& now, std::size_t from) {
    const auto same = [&](const Slot& a, const Slot& b) { return before.size - a.from == now.size - b.from && before.size - a.to == now.size - b.to; };
    const auto most = static_cast<std::ptrdiff_t>(std::min(before.all.size(), now.all.size()));
    std::ptrdiff_t count = 0;
    while (count < most && now.all.rbegin()[count].from >= from && same(before.all.rbegin()[count], now.all.rbegin()[count])) ++count;
    return count;
}

} // namespace

// The parser does not see slots, so it cannot tell that one of several lines
// came or went. Those that end in front of the edits are the same as before.
// Behind the edits, the distance to the end of the text tells.
void Reader::compare_slots(const std::vector<Slot>& before, std::size_t size_before) {
    if ((before.empty() && m_slots.empty()) || m_changed.empty()) return;
    std::size_t from = m_text.line_start(m_changed.parts().front().first);
    std::size_t to = m_text.line_end(std::min(m_changed.parts().back().last, m_text.line_count()) - 1);
    const auto reach = [&](const std::vector<Slot>& slots) {
        const auto first = std::ranges::upper_bound(slots, from, {}, &Slot::to);
        if (first != slots.end()) from = std::min(from, first->from);
    };
    reach(before);
    reach(m_slots);
    const std::ptrdiff_t same = same_at_end({before, size_before}, {m_slots, m_text.size()}, to);
    const auto old = before.rbegin() + same;
    const auto now = m_slots.rbegin() + same;
    if (now != m_slots.rend()) to = std::max(to, now->to);
    if (old != before.rend() && size_before - old->to <= m_text.size()) to = std::max(to, m_text.size() - (size_before - old->to));
    m_changed.add({m_text.position(from).line, m_text.position(to).line + 1});
}

Layer Reader::file() const { return {*m_grammar, m_tree.get(), m_text, m_between.empty() ? nullptr : &m_between}; }

void Reader::compare(const TSTree* old) {
    if (!old) {
        m_changed.add({0, m_text.line_count()});
        return;
    }
    std::uint32_t count = 0;
    TSRange* const ranges = ts_tree_get_changed_ranges(old, m_tree.get(), &count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const int last = static_cast<int>(ranges[i].end_point.row);
        m_changed.add({static_cast<int>(ranges[i].start_point.row), std::min(last + 1, m_text.line_count())});
    }
    std::free(ranges);
}

void Reader::give_up() {
    m_grammar = nullptr;
    m_parser = nullptr;
    m_tree = nullptr;
    m_embedded.forget();
    m_changed.add({0, m_text.line_count()});
    m_loaded = false;
    m_stopped = false;
    m_last_wait = std::max(kFirstWait, m_last_wait * 2);
    m_wait = m_last_wait;
}

LineSet Reader::take_changed() { return std::exchange(m_changed, {}); }

Tree Reader::tree() const { return Tree(m_tree ? ts_tree_copy(m_tree.get()) : nullptr); }

Rows Reader::paint(Lines lines) {
    lines = common(lines, {0, m_text.line_count()});
    if (!m_tree) return guess(lines);
    Rows out;
    out.first = lines.first;
    // Too long lines are left out, and split what is painted in one go.
    int run = lines.first;
    for (int line = lines.first; line <= lines.last; ++line) {
        const bool stop = line == lines.last || m_text.line_end(line) - m_text.line_start(line) > kLongestLine;
        if (!stop) continue;
        paint_run({run, line}, out);
        if (line < lines.last) out.spans.emplace_back();
        run = line + 1;
    }
    return out;
}

Rows Reader::guess(Lines lines) const {
    const bool only_slots = m_language.id == kSlotWords;
    if (lines.empty() || (m_slots.empty() && !only_slots)) return scan(m_language, m_text, lines);
    Painter painter(m_text, lines);
    if (!only_slots) painter.add(scan(m_language, m_text, lines));
    paint_slots(painter, m_slots, m_text, m_language);
    return painter.rows();
}

void Reader::paint_run(Lines run, Rows& out) {
    if (run.empty()) return;
    Painter painter(m_text, run);
    painter.add(*m_grammar, ts_tree_root_node(m_tree.get()));
    fill_holes(painter, run);
    m_embedded.paint(painter, file());
    paint_slots(painter, m_slots, m_text, m_language);
    std::ranges::move(painter.rows().spans, std::back_inserter(out.spans));
}

// A dialect the parser does not know and a line that is not finished yet keep
// the colours of their texts, numbers and keywords.
void Reader::fill_holes(Painter& painter, Lines run) const {
    if (m_language.keywords.empty() || holds_sentences(*m_grammar, m_language)) return;
    const std::vector<Unread> places = unread(ts_tree_root_node(m_tree.get()), painter.from(), painter.to());
    if (!places.empty()) painter.add(scan_alone(m_language, m_text, run), places);
}

// What a walk through all trees has found so far.
struct Reader::Finds {
    const Shape& shape;
    const Pause& stop;
    std::vector<Fold> folds;
    std::vector<FoundSymbol> symbols;
};

std::optional<Outline> Reader::outline_by_words(const Shape& shape, const Pause& stop) const {
    std::optional<std::vector<Symbol>> found = definitions(m_language, m_text, shape, stop);
    if (!found) return std::nullopt;
    Outline out;
    add_folds(m_language, m_text, shape, out.folds);
    out.symbols = std::move(*found);
    std::ranges::move(folds_of(out.symbols, shape), std::back_inserter(out.folds));
    tidy(out.folds);
    return out;
}

bool Reader::look_at(const Grammar& grammar, const TSTree* tree, Finds& finds) const {
    return add_folds({tree, grammar.language, finds.shape, finds.stop}, finds.folds) && add_symbols({grammar, tree, m_text, finds.stop}, finds.symbols);
}

bool Reader::look_through(const Layer& layer, Finds& finds) {
    if (!look_at(layer.grammar, layer.tree, finds)) return false;
    for (const TSNode part : parts_with_symbols({layer.grammar, layer.tree, m_text, finds.stop})) {
        const Embedded::Reading inner = m_embedded.read_at(layer, part);
        if (inner.tree && !look_at(*inner.grammar, inner.tree.get(), finds)) return false;
    }
    return true;
}

std::optional<Outline> Reader::outline(const Pause& stop) {
    // Without colours there is nothing to fold either: plain text stays as it is.
    if (!m_tree && m_language.keywords.empty()) return Outline{};
    const Shape shape(m_text);
    if (!m_tree) return outline_by_words(shape, stop);
    Finds finds{shape, stop, {}, {}};
    if (!look_through(file(), finds)) return std::nullopt;
    for (const Layer& page : m_embedded.pages(m_text)) {
        if (!look_through(page, finds)) return std::nullopt;
    }
    if (stop && stop()) return std::nullopt;
    Outline out{std::move(finds.folds), tidy(std::move(finds.symbols))};
    std::ranges::move(stretch_headings(out.symbols, shape), std::back_inserter(out.folds));
    std::ranges::move(folds_of(m_slots, m_text, shape), std::back_inserter(out.folds));
    tidy(out.folds);
    return out;
}

std::vector<std::vector<Span>> colour(const Language& language, const text::Text& text) {
    Reader reader(language);
    if (!reader.read(text, after_work(kPatience))) reader.give_up();
    return reader.paint({0, text.line_count()}).spans;
}

} // namespace guoi::syntax
