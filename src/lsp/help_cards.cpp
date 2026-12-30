// The two cards: what is under the pointer, and what a call wants.
#include "lsp/help_state.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <algorithm>

namespace guoi::lsp {

namespace {

// An answer within this time comes in one card with the problem, not after it.
constexpr float kPatience = 0.15f;
constexpr float kPause = 0.05f; // typing and moving come together, one question is enough
constexpr std::size_t kMostProblems = 4;
constexpr std::size_t kMostPassages = 2; // about arguments: the card is there while one types
constexpr float kInset = 15; // the words of a card stand right under or over the word

bool holds(const text::Range& range, text::Position at) {
    if (range.start == range.end) return range.start.line == at.line; // a place without words counts for its line
    return range.start <= at && at < range.end;
}

} // namespace

// ── explaining ──────────────────────────────────────────────────────────────

std::vector<editor::Mark> Help::State::problems_at(text::Position at) const {
    std::vector<editor::Mark> out;
    std::copy_if(view.marks().begin(), view.marks().end(), std::back_inserter(out), [at](const editor::Mark& mark) { return holds(mark.range, at); });
    std::stable_sort(out.begin(), out.end(), [](const editor::Mark& a, const editor::Mark& b) { return a.level < b.level; });
    if (out.size() > kMostProblems) out.resize(kMostProblems);
    return out;
}

void Help::State::explain(text::Position at, bool by_hand) {
    stop_explaining();
    const int turn = explain_turn;
    explain_by_hand = by_hand;
    explained.problems = problems_at(at);
    if (by_hand && explained.problems.empty()) {
        explained.problems = problems_at(view.caret());
        if (explained.problems.empty() && !can_ask()) return;
    }
    const auto weak = weak_from_this();
    servers.hover(path, at, [weak, turn, at](std::optional<Hover> hover) {
        const auto self = weak.lock();
        if (self && self->explain_turn == turn) self->read(std::move(hover), at);
    });
    if (explained.problems.empty()) return;
    platform::after(kPatience, [weak, turn, at] {
        const auto self = weak.lock();
        if (self && self->explain_turn == turn && !self->explaining.shown()) self->show_explained(at);
    });
}

// Takes the words of the answer apart, on another thread: some are long.
void Help::State::read(std::optional<Hover> hover, text::Position at) {
    if (!hover || hover->markdown.empty()) return answered(at, {});
    const text::Position start = hover->range && hover->range->start.line == at.line ? hover->range->start : at;
    const auto read = [markdown = std::move(hover->markdown), &language = language] { return read_passages(markdown, language); };
    platform::in_background(read, [weak = weak_from_this(), turn = explain_turn, start](std::vector<Passage> passages) {
        const auto self = weak.lock();
        if (self && self->explain_turn == turn) self->answered(start, std::move(passages));
    });
}

void Help::State::answered(text::Position at, std::vector<Passage> passages) {
    explained.passages = std::move(passages);
    if (!explained.empty()) return show_explained(at);
    if (explain_by_hand) look::say("Nothing to explain here");
}

void Help::State::show_explained(text::Position at) {
    FittedCard::Content content;
    content.at = at;
    content.width = width_of(explained);
    content.shift = -kInset;
    content.build = [weak = weak_from_this()](bamboo::Ui& ui) {
        const auto self = weak.lock();
        return self ? draw_explained(ui, self->explained) : bamboo::div();
    };
    explaining.show(std::move(content));
}

void Help::State::stop_explaining() {
    ++explain_turn;
    explaining.hide();
    explained = {};
}

// ── arguments ───────────────────────────────────────────────────────────────

// The caret, or the start of what is chosen: a suggestion such as
// "price(${1:count})" chooses its first place, and the call is read up to there.
text::Position Help::State::place_in_call() const { return view.selection().start; }

// The sign that begins a call or its next argument here, 0 when there is none.
char Help::State::call_sign(char typed, bool changed) const {
    const text::Position at = place_in_call();
    const std::string line = document.text().line(at.line);
    // A suggestion such as "price($1)" brings the sign without typing it.
    const char before = at.column > 0 && at.column <= static_cast<int>(line.size()) ? line[static_cast<std::size_t>(at.column) - 1] : '\0';
    const char sign = typed != 0 ? typed : before;
    if ((!changed && typed == 0) || sign == 0 || document.cursors().size() > 1) return 0;
    if (servers.argument_signs(path).find(sign) == std::string::npos || (typed == 0 && sign != '(')) return 0;
    return sign;
}

// Called for every sign that was typed, and with 0 when the caret moved.
void Help::State::look_for_arguments(char typed) {
    const bool changed = std::exchange(seen_version, document.version()) != document.version();
    if (!describing.shown()) {
        const char sign = call_sign(typed, changed);
        if (sign == 0) return;
        if (sign == '(') closed_label.clear();
    }
    if (std::exchange(arguments_wait, true)) return;
    platform::after(kPause, [weak = weak_from_this()] {
        const auto self = weak.lock();
        if (!self) return;
        self->arguments_wait = false;
        self->ask_for_arguments();
    });
}

void Help::State::ask_for_arguments() {
    const int turn = ++arguments_turn;
    const auto weak = weak_from_this();
    servers.signature(path, place_in_call(), [weak, turn](std::optional<Signature> signature) {
        const auto self = weak.lock();
        if (!self || self->arguments_turn != turn) return;
        if (!signature || signature->label.empty()) return self->stop_describing();
        if (signature->label == self->closed_label) return;
        if (self->describing.shown() && signature->markdown == self->arguments.signature.markdown) return self->show_arguments(std::move(*signature));
        const auto read = [markdown = signature->markdown, &language = self->language] { return read_passages(markdown, language); };
        platform::in_background(read, [weak, turn, signature = std::move(*signature)](std::vector<Passage> passages) {
            const auto again = weak.lock();
            if (!again || again->arguments_turn != turn) return;
            if (passages.size() > kMostPassages) passages.resize(kMostPassages);
            again->arguments.passages = std::move(passages);
            again->show_arguments(signature);
        });
    });
}

void Help::State::show_arguments(Signature signature) {
    // It stays where the call began, however much is typed after that.
    if (!describing.shown() || signature.label != arguments.signature.label) call = place_in_call();
    arguments.signature = std::move(signature);
    FittedCard::Content content;
    content.at = call;
    content.width = width_of(arguments);
    content.shift = -kInset;
    content.build = [weak = weak_from_this()](bamboo::Ui& ui) {
        const auto self = weak.lock();
        return self ? draw_arguments(ui, self->arguments) : bamboo::div();
    };
    describing.show(std::move(content));
}

void Help::State::stop_describing() {
    ++arguments_turn;
    describing.hide();
    arguments = {};
}

} // namespace guoi::lsp
