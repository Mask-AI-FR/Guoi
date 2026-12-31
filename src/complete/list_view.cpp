#include "complete/list_view.hpp"

#include "look/widgets.hpp"
#include "text/columns.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace guoi::complete {

namespace {

using bamboo::Color;
using bamboo::div;
using bamboo::Element;
using bamboo::px;

constexpr int kRowsShown = 8;
constexpr float kPadding = 5;
constexpr float kRowPadding = 9;
constexpr float kNarrow = 300;
constexpr float kWide = 440;
constexpr float kFooter = 34;
constexpr float kBetween = 12;     // a name and its type
constexpr float kLeastDetail = 90; // a type cut shorter than this says nothing
constexpr float kUsualDetail = 8;  // letters, for a type that is not known yet
constexpr std::size_t kMostHelp = 200; // letters read for the line at the bottom
constexpr std::string_view kScroll = "suggestions";

Color colour_of(ItemKind kind) {
    using syntax::Kind;
    switch (kind) {
    case ItemKind::function: case ItemKind::method: return look::code_colour(Kind::function);
    case ItemKind::type: case ItemKind::module: return look::code_colour(Kind::type);
    case ItemKind::keyword: case ItemKind::snippet: return look::code_colour(Kind::keyword);
    case ItemKind::constant: return look::code_colour(Kind::constant);
    case ItemKind::word: case ItemKind::variable: case ItemKind::property: case ItemKind::file: case ItemKind::other:
        return look::code_colour(Kind::plain);
    }
    return look::code_colour(Kind::plain);
}

// Said at the bottom when nobody wrote a help text.
std::string_view name_of_kind(ItemKind kind) {
    switch (kind) {
    case ItemKind::function: return "Function";
    case ItemKind::method: return "Method";
    case ItemKind::type: return "Type";
    case ItemKind::variable: return "Variable";
    case ItemKind::property: return "Property";
    case ItemKind::constant: return "Constant";
    case ItemKind::module: return "Module";
    case ItemKind::keyword: return "Keyword";
    case ItemKind::snippet: return "Snippet";
    case ItemKind::word: return "Word";
    case ItemKind::file: return "File";
    case ItemKind::other: return "";
    }
    return "";
}

float code_width(std::string_view words) {
    return bamboo::txt::api::measure(words, look::kTextSize, 0, look::kCodeFont, bamboo::FontWeight::Regular, false).width;
}

// The letters that were typed keep the colour, the rest steps back.
Element name(const Row& row) {
    const Item& item = row.candidate->item;
    const Color colour = colour_of(item.kind);
    // Two names that look the same may differ by a sign that nobody can see.
    const std::string seen = text::all_seen(item.label);
    Element out = bamboo::text(seen).font_family(look::kCodeFont).text_size(look::kTextSize).text_color(colour);
    out.text_selectable(false).ellipsis().grow().min_w(px(0));
    if (seen != item.label) return out; // the letters stand in other places than those counted below
    // A source may compare another text than it shows, such as "@media" for "media".
    const Compared both = compared(*row.candidate);
    const std::size_t shift = item.label.find(both.text);
    std::vector<int> places;
    if (both.typed.empty() || shift == std::string::npos || fit(both.typed, both.text, &places) == 0) return out;
    std::vector<bamboo::TextRun> runs;
    std::size_t next = 0;
    for (std::size_t at = 0; at < item.label.size(); ++at) {
        const bool typed = next < places.size() && at == shift + static_cast<std::size_t>(places[next]);
        if (typed) ++next;
        const Color own = typed ? colour : look::tokens().soft;
        if (runs.empty() || std::exchange(runs.back().underline, false) != typed) {
            runs.emplace_back();
            runs.back().color = own;
        }
        runs.back().text += item.label[at];
        runs.back().underline = typed;
    }
    for (bamboo::TextRun& run : runs) {
        run.underline = false;
        run.strikethrough = item.outdated;
    }
    return out.text_runs(std::move(runs));
}

// The name comes first, its type gets what is left.
float detail_width(const Item& item, float width) {
    const float letter = code_width("M");
    const float left = width - 2 * kListInset - kBetween - static_cast<float>(item.label.size()) * letter;
    const float whole = static_cast<float>(item.detail.size()) * letter + 1;
    if (whole <= left) return whole;
    return left < kLeastDetail ? 0 : left;
}

Element draw_row(const Row& row, bool chosen, float width) {
    const look::Tokens& t = look::tokens();
    Element out = div().flex_row().items_center().gap(kBetween).h(px(look::kRow)).px(kRowPadding).rounded(6).shrink(0);
    if (chosen) out.bg(t.lift_pick);
    out.child(name(row));
    const Item& item = row.candidate->item;
    const float room = item.detail.empty() ? 0 : detail_width(item, width);
    if (room > 0) out.child(look::label(item.detail, t.soft).font_family(look::kCodeFont).shrink(0).max_w(px(room)));
    if (!chosen) {
        bamboo::Style over = out.style();
        over.bg = bamboo::with_alpha(t.lift_pick, 0.5f);
        out.hover_style(over);
    }
    return out;
}

Element footer(const Item& item) {
    const look::Tokens& t = look::tokens();
    Element out = div().flex_row().items_center().gap(12).h(px(kFooter)).px(kRowPadding + kPadding).shrink(0);
    std::string help = first_line(item.about);
    if (help.empty()) help = item.signature.empty() ? name_of_kind(item.kind) : item.signature;
    out.child(look::label(help, t.soft, look::kSmallText).grow().min_w(px(0)));
    return out.child(look::key_cap("Tab", true));
}

// Only the rows that can be seen are made, between two empty boxes.
Element draw_rows(bamboo::Ui& ui, List& list, const std::function<void(int)>& take) {
    const int count = static_cast<int>(list.rows.size());
    const float seen = static_cast<float>(std::min(count, kRowsShown)) * look::kRow;
    float offset = ui.scroll_offset(kScroll);
    if (std::exchange(list.reveal, false)) {
        const float top = static_cast<float>(list.chosen) * look::kRow;
        offset = std::clamp(offset, std::max(0.0f, top + look::kRow - seen), top);
        ui.set_scroll_offset(kScroll, offset);
    }
    list.first = std::clamp(static_cast<int>(offset / look::kRow), 0, count);
    const int first = std::max(0, list.first - 2);
    const int last = std::min(count, first + kRowsShown + 5);
    Element rows = look::scroll_area(kScroll);
    // One goes through it with the keyboard: the bar says without the mouse that more comes.
    rows.style().scroll.reveal = bamboo::ScrollbarReveal::Visible;
    rows.virtualized().virtual_row_height(look::kRow).virtual_overscan_rows(2);
    rows.child(div().h(px(static_cast<float>(first) * look::kRow)).shrink(0));
    for (int i = first; i < last; ++i) {
        rows.child(draw_row(list.rows[static_cast<std::size_t>(i)], i == list.chosen, list.width).on_click([take, i] { take(i); }).cursor(bamboo::Cursor::Hand));
    }
    rows.child(div().h(px(static_cast<float>(count - last) * look::kRow)).shrink(0));
    return look::bar_beside(std::move(rows), kPadding).grow(0).h(px(seen)).shrink(0);
}

// A line without the spaces around it and without the signs of a heading.
std::string_view inside(std::string_view line) {
    const std::size_t begin = line.find_first_not_of(" #\t\r");
    if (begin == std::string_view::npos) return {};
    return line.substr(begin, line.find_last_not_of(" \r") + 1 - begin);
}

// Adds a line without the signs Markdown uses for bold words and code.
void add_plain(std::string& out, std::string_view line) {
    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == '`' || line[i] == '*') continue;
        if (line[i] == '\\' && i + 1 < line.size()) ++i;
        out += line[i];
    }
}

} // namespace

float list_width(const std::vector<Row>& rows) {
    float widest = 0;
    for (const Row& row : rows) {
        const Item& item = row.candidate->item;
        // A server that tells the type later should not make the list jump then.
        const bool later = item.detail.empty() && row.candidate->trust == Trust::server;
        const float detail = later ? kUsualDetail : std::min(static_cast<float>(item.detail.size()), 24.0f);
        widest = std::max(widest, static_cast<float>(item.label.size()) + (detail > 0 ? detail + 2 : 0));
    }
    // Counting letters is enough: every letter of the code font is as wide.
    return std::ceil(std::clamp(widest * code_width("M") + 2 * kListInset + 8, kNarrow, kWide));
}

float list_height(const List& list) {
    if (list.rows.empty()) return 2 + 2 * kPadding + look::kRow;
    return 2 + 2 * kPadding + static_cast<float>(std::min(static_cast<int>(list.rows.size()), kRowsShown)) * look::kRow + 1 + kFooter;
}

bamboo::Element draw_list(bamboo::Ui& ui, List& list, const std::function<void(int)>& take) {
    const look::Tokens& t = look::tokens();
    Element out = div().flex_col().w(px(list.width)).h(px(list_height(list))).rounded(10).border(1, t.edge).bg(t.lift).shadow(40, 18, t.shadow).clip();
    if (list.rows.empty()) {
        out.child(div().flex_row().items_center().h(px(look::kRow + 2 * kPadding)).px(kRowPadding + kPadding).child(look::label(list.empty, t.soft)));
        return out;
    }
    out.child(div().flex_col().p(kPadding).shrink(0).child(draw_rows(ui, list, take)));
    out.child(div().h(px(1)).bg(t.line).shrink(0));
    out.child(footer(list.rows[static_cast<std::size_t>(list.chosen)].candidate->item));
    return out;
}

namespace {

// "Price of this line. It is in cents." is one sentence too many. A dot among
// the first signs does not count as an end.
void cut_to_one_sentence(std::string& words) {
    if (const std::size_t stop = words.find(". "); stop != std::string::npos && stop > 12) words.resize(stop + 1);
}

} // namespace

std::string first_line(std::string_view markdown) {
    std::string out;
    bool in_code = false;
    while (!markdown.empty() && out.size() <= kMostHelp) {
        const std::size_t end = std::min(markdown.find('\n'), markdown.size());
        const std::string_view line = inside(markdown.substr(0, end));
        markdown.remove_prefix(std::min(end + 1, markdown.size()));
        const bool is_fence = line.starts_with("```");
        if (is_fence) in_code = !in_code;
        if (is_fence || in_code || line.starts_with("---")) continue;
        if (line.empty() && !out.empty()) break;
        if (!out.empty()) out += ' ';
        add_plain(out, line);
    }
    cut_to_one_sentence(out);
    return out;
}

} // namespace guoi::complete
