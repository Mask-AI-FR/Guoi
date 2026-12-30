#include "lsp/passages_view.hpp"

#include "look/widgets.hpp"
#include "text/columns.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace guoi::lsp {

namespace {

using bamboo::Color;
using bamboo::div;
using bamboo::Element;
using bamboo::FontWeight;
using bamboo::px;
using bamboo::TextRun;
using look::tokens;
using Line = std::vector<Piece>;

constexpr float kWidest = 520;     // longer lines of words are hard to read
constexpr float kWidestCode = 640; // 80 letters, as wide as most code is written
constexpr float kSide = 14;
constexpr float kTop = 10;
constexpr float kGap = 9;       // between two passages
constexpr float kItemGap = 4;   // between two items of a list
constexpr float kIndent = 14;   // of an item, for each step
constexpr float kMark = 14;     // the room of "•"
constexpr float kIcon = 15;
constexpr float kButton = 28;   // an icon button; the first line of a problem stands in its middle
constexpr float kCodeSize = 12.5f;
constexpr float kCodeLeading = 1.5f;
constexpr float kTextLeading = 1.45f;

FontWeight weight_of(Piece::Look look) { return look == Piece::Look::strong ? FontWeight::Medium : FontWeight::Regular; }

// Words step back a little, so that names and code in them stand out.
TextRun run_of(const Piece& piece, bool in_code) {
    TextRun out;
    out.text = piece.words;
    out.weight = weight_of(piece.look);
    out.italic = piece.look == Piece::Look::emphasis;
    if (piece.look == Piece::Look::code) out.font_family = std::string(look::kCodeFont);
    if (in_code) out.color = look::code_colour(piece.kind);
    else out.color = piece.look == Piece::Look::strong || piece.look == Piece::Look::code ? tokens().text : tokens().soft;
    return out;
}

Element draw_line(const Line& line, bool in_code) {
    std::string words;
    std::vector<TextRun> runs;
    for (const Piece& piece : line) {
        words += piece.words;
        runs.push_back(run_of(piece, in_code));
    }
    if (words.empty()) words = " "; // an empty line of code is as high as the others
    Element out = look::label(words, tokens().soft, in_code ? kCodeSize : look::kTextSize);
    if (in_code) out.font_family(look::kCodeFont);
    out.text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(in_code ? kCodeLeading : kTextLeading).min_w(px(0));
    if (!runs.empty()) out.text_runs(std::move(runs));
    return out;
}

// Takes the spaces before a line of code away and says how wide they were.
float cut_indent(Line& line) {
    std::size_t spaces = 0;
    while (!line.empty()) {
        std::string& words = line.front().words;
        const std::size_t first = std::min(words.find_first_not_of(' '), words.size());
        spaces += first;
        words.erase(0, first);
        if (!words.empty()) break;
        line.erase(line.begin());
    }
    return static_cast<float>(spaces) * bamboo::txt::api::measure("0", kCodeSize, 0, look::kCodeFont, FontWeight::Regular, false).width;
}

// The rest of a line that is too long stands below its beginning, not at the edge.
Element draw_code(Line line) {
    const float indent = cut_indent(line);
    Element words = draw_line(line, true);
    if (indent == 0) return words;
    return div().flex_row().child(div().w(px(indent)).shrink(0)).child(words.grow());
}

Element draw_lines(const Passage& passage) {
    const bool code = passage.kind == Passage::Kind::code;
    Element out = div().flex_col().min_w(px(0));
    for (const Line& line : passage.lines) out.child((code ? draw_code(line) : draw_line(line, false)).shrink(0));
    return out;
}

float mark_width(const Passage& passage) { return passage.mark.size() > 3 ? kMark + 8 : kMark; }

Element draw_passage(const Passage& passage) {
    if (passage.kind == Passage::Kind::line) return look::line_between();
    if (passage.kind != Passage::Kind::item) return draw_lines(passage).shrink(0);
    Element out = div().flex_row().shrink(0).pl(kIndent * static_cast<float>(passage.depth));
    out.child(look::label(passage.mark, tokens().soft).leading(kTextLeading).w(px(mark_width(passage))).shrink(0));
    return out.child(draw_lines(passage).grow());
}

float gap_before(const std::vector<Passage>& passages, std::size_t index) {
    if (index == 0) return 0;
    const bool in_list = passages[index].kind == Passage::Kind::item && passages[index - 1].kind == Passage::Kind::item;
    return in_list ? kItemGap : kGap;
}

void add_passages(Element& out, const std::vector<Passage>& passages) {
    for (std::size_t i = 0; i < passages.size(); ++i) {
        const float gap = gap_before(passages, i);
        if (gap > 0) out.child(div().h(px(gap)).shrink(0));
        out.child(draw_passage(passages[i]));
    }
}

float width_of(const Line& line, bool in_code) {
    float out = 0;
    for (const Piece& piece : line) {
        const bool code = piece.look == Piece::Look::code;
        out += bamboo::txt::api::measure(piece.words, in_code ? kCodeSize : look::kTextSize, 0, code ? look::kCodeFont : look::kTextFont, weight_of(piece.look), piece.look == Piece::Look::emphasis).width;
    }
    return out;
}

struct Width {
    float words = 0;
    float code = 0;
};

Width width_of(const std::vector<Passage>& passages) {
    Width out;
    for (const Passage& passage : passages) {
        const bool in_code = passage.kind == Passage::Kind::code;
        const float before = passage.kind == Passage::Kind::item ? kIndent * static_cast<float>(passage.depth) + mark_width(passage) : 0;
        float& widest = in_code ? out.code : out.words;
        for (const Line& line : passage.lines) widest = std::max(widest, before + width_of(line, in_code));
    }
    return out;
}

// A hair more than it needs: a rounded width would break the last word.
float card_width(const Width& inside) {
    constexpr float kAround = 2 * kSide + 4;
    return std::ceil(std::max(std::min(inside.words + kAround, kWidest), std::min(inside.code + kAround, kWidestCode)));
}

// ── problems ────────────────────────────────────────────────────────────────

struct Sign {
    std::string_view icon;
    Color colour;
};
Sign sign_of(editor::Mark::Level level) {
    using Level = editor::Mark::Level;
    if (level == Level::error) return {"AlertCircle", tokens().error};
    if (level == Level::warning) return {"AlertTriangle", tokens().warning};
    return {"Info", tokens().info};
}

// "Pyright, reportUndefinedVariable"
std::string origin_of(const editor::Mark& mark) { return mark.source.empty() || mark.code.empty() ? mark.source + mark.code : mark.source + ", " + mark.code; }

constexpr float kAboveProblem = (kButton - look::kTextSize * kTextLeading) / 2;

Element draw_problem(bamboo::Ui& ui, const editor::Mark& mark) {
    const Sign sign = sign_of(mark.level);
    Element words = div().flex_col().grow().min_w(px(0)).gap(2).pt(kAboveProblem);
    words.child(look::label(mark.message, tokens().text).text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(kTextLeading));
    const std::string origin = origin_of(mark);
    if (!origin.empty()) words.child(look::label(origin, tokens().soft, look::kSmallText));
    Element out = div().flex_row().gap(9).shrink(0);
    out.child(div().pt((kButton - kIcon) / 2).shrink(0).child(look::icon(sign.icon, kIcon, sign.colour)));
    out.child(std::move(words));
    out.child(look::icon_button(ui, "Copy", "Copy this message", [&ui, message = mark.message] {
        ui.set_clipboard_text(message);
        look::say("Copied");
    }).shrink(0));
    return out;
}

float width_of(const editor::Mark& mark) {
    constexpr float kAround = kIcon + 9 + 9 + kButton; // the icon, the button and what is between
    float widest = 0;
    const auto measured = [](std::string_view words, float size) { return bamboo::txt::api::measure(text::all_seen(words), size, 0, look::kTextFont, FontWeight::Regular, false).width; };
    for (std::string_view rest = mark.message; !rest.empty();) {
        const std::size_t end = std::min(rest.find('\n'), rest.size());
        widest = std::max(widest, measured(rest.substr(0, end), look::kTextSize));
        rest.remove_prefix(std::min(end + 1, rest.size()));
    }
    return kAround + std::max(widest, measured(origin_of(mark), look::kSmallText));
}

} // namespace

float width_of(const Explained& explained) {
    Width inside = width_of(explained.passages);
    for (const editor::Mark& mark : explained.problems) inside.words = std::max(inside.words, width_of(mark));
    return card_width(inside);
}

Element draw_explained(bamboo::Ui& ui, const Explained& explained) {
    Element out = div().flex_col().px(kSide).pt(explained.problems.empty() ? kTop : kTop - kAboveProblem).pb(explained.passages.empty() ? kTop - kAboveProblem : kTop);
    for (std::size_t i = 0; i < explained.problems.size(); ++i) {
        if (i > 0) out.child(div().h(px(kItemGap)).shrink(0));
        out.child(draw_problem(ui, explained.problems[i]));
    }
    if (!explained.problems.empty() && !explained.passages.empty()) out.child(div().pt(kGap - kAboveProblem).pb(kGap).shrink(0).child(look::line_between()));
    add_passages(out, explained.passages);
    return out;
}

// ── arguments ───────────────────────────────────────────────────────────────

namespace {

// "cost(amount: int, tax: float)" in three parts, the middle one at the caret.
Line label_pieces(const Signature& signature) {
    const auto from = static_cast<std::size_t>(std::clamp(signature.from, 0, static_cast<int>(signature.label.size())));
    const auto to = static_cast<std::size_t>(std::clamp(signature.to, static_cast<int>(from), static_cast<int>(signature.label.size())));
    Line out;
    for (const auto& [words, now] : {std::pair(signature.label.substr(0, from), false), {signature.label.substr(from, to - from), true}, {signature.label.substr(to), false}}) {
        if (!words.empty()) out.push_back({words, now ? Piece::Look::code : Piece::Look::plain});
    }
    return out;
}

std::string which_one(const Signature& signature) { return signature.count > 1 ? std::to_string(signature.number) + " of " + std::to_string(signature.count) : std::string(); }

} // namespace

float width_of(const Arguments& arguments) {
    const auto measured = [](std::string_view words, float size, std::string_view font) { return bamboo::txt::api::measure(words, size, 0, font, FontWeight::Regular, false).width; };
    const std::string number = which_one(arguments.signature);
    float label = measured(text::all_seen(arguments.signature.label), kCodeSize, look::kCodeFont);
    if (!number.empty()) label += 14 + measured(number, look::kSmallText, look::kTextFont);
    Width inside = width_of(arguments.passages);
    inside.code = std::max(inside.code, label);
    return card_width(inside);
}

Element draw_arguments(bamboo::Ui&, const Arguments& arguments) {
    std::vector<TextRun> runs;
    for (const Piece& piece : label_pieces(arguments.signature)) {
        const bool now = piece.look == Piece::Look::code;
        TextRun run;
        run.text = text::all_seen(piece.words); // these are what is drawn, not the words of the label below
        run.color = now ? tokens().text : tokens().soft;
        run.weight = now ? FontWeight::Medium : FontWeight::Regular;
        runs.push_back(std::move(run));
    }
    Element label = look::label(arguments.signature.label, tokens().soft, kCodeSize).font_family(look::kCodeFont);
    label.text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(kCodeLeading).grow().min_w(px(0)).text_runs(std::move(runs));
    Element first = div().flex_row().gap(14).shrink(0).child(std::move(label));
    const std::string number = which_one(arguments.signature);
    if (!number.empty()) first.child(look::label(number, tokens().soft, look::kSmallText).leading(kCodeLeading).shrink(0));
    Element out = div().flex_col().px(kSide).py(8).child(std::move(first));
    if (arguments.passages.empty()) return out;
    out.child(div().h(px(5)).shrink(0));
    add_passages(out, arguments.passages);
    return out;
}

} // namespace guoi::lsp
