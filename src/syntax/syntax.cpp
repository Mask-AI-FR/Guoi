#include "syntax/syntax.hpp"

#include "platform/tasks.hpp"
#include "syntax/around.hpp"
#include "syntax/line_colours.hpp"
#include "syntax/reading.hpp"

#include <algorithm>
#include <utility>

namespace guoi::syntax {

// Everything here belongs to the window thread, except `reader` while a round
// runs and what is in `shared`.
struct Syntax::State : std::enable_shared_from_this<Syntax::State> {
    const Language* language = nullptr;
    std::function<void()> ready;

    text::Text text;
    Tree tree; // moves along with the text, like the colours
    LineColours colours;
    std::vector<Fold> folds;
    std::vector<Symbol> symbols;

    std::shared_ptr<Reader> reader;
    std::shared_ptr<Shared> shared = std::make_shared<Shared>();
    bool busy = false;
    bool fresh = false;
    int edition = 0;                   // counts whole new texts
    int edits = 0;                     // counts edits, to notice a pause
    std::vector<text::Change> waiting; // edits the running or last round does not know
    LineSet todo;
    int centre = 0;
    bool outline_old = false; // folds and symbols are of an older text
    bool pausing = false;     // nobody types at the moment

    Lines asked; // lines without colours that somebody wanted to draw
    bool looking = false;

    void start();
    void read_in_background(Round round);
    void finish(Left left);
    void wait_for_pause();
    void take(std::vector<Rows> rows);
    void take(Outline outline);
    void take(Tree now);
    void forget(const LineSet& lines);
    void move_outline(const text::Change& change);
    void ask(int line);
    void look();
};

namespace {

// In bigger files folds and functions are looked for when somebody stops
// typing: going through the whole file for each letter would heat the computer.
constexpr int kSmallFile = 3000;
constexpr float kPause = 0.4f;

const std::vector<Span> kNoSpans;

bool word_sign(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || static_cast<unsigned char>(c) >= 0x80;
}

text::Position moved(text::Position at, const text::Change& change) {
    if (at <= change.start) return at;
    if (at < change.old_end) return change.start;
    if (at.line > change.old_end.line) return {at.line + change.new_end.line - change.old_end.line, at.column};
    return {change.new_end.line, at.column + change.new_end.column - change.old_end.column};
}

// Freeing the tree of a big file takes a while: not on the window thread.
void free_elsewhere(Tree tree) {
    if (!tree) return;
    platform::in_background([kept = std::make_shared<Tree>(std::move(tree))] { kept->reset(); });
}

} // namespace

void Syntax::State::start() {
    const bool with_outline = outline_old && (fresh || pausing || text.line_count() <= kSmallFile);
    const bool has_work = fresh || with_outline || !waiting.empty() || !todo.empty();
    if (busy || !has_work) return;
    busy = true;
    if (with_outline) outline_old = false;
    shared->newer = false;
    if (!reader) reader = std::make_shared<Reader>(*language);
    read_in_background({text, std::exchange(waiting, {}), std::exchange(fresh, false), std::exchange(todo, {}), centre, with_outline});
}

void Syntax::State::read_in_background(Round round) {
    platform::in_background([round = std::move(round), reader = reader, shared = shared, weak = weak_from_this(), of = edition]() mutable {
        // Results of a file that was closed are dropped, and so are those of a
        // text that was replaced as a whole. `gone` is asked first: holding the
        // state here for a moment could make this thread the one that frees it.
        const auto send = [&](auto task) {
            platform::on_window([weak, shared, of, task = std::make_shared<decltype(task)>(std::move(task))] {
                if (shared->gone) return;
                const auto state = weak.lock();
                if (state && state->edition == of) (*task)(*state);
            });
        };
        const Results results{
            [&](Tree now) { send([now = std::move(now)](State& state) mutable { state.take(std::move(now)); }); },
            [&](std::vector<Rows> rows) { send([rows = std::move(rows)](State& state) mutable { state.take(std::move(rows)); }); },
            [&](LineSet lines) { send([lines = std::move(lines)](State& state) { state.forget(lines); }); },
            [&](Outline found) { send([found = std::move(found)](State& state) mutable { state.take(std::move(found)); }); },
        };
        Left left = run(std::move(round), *reader, *shared, results);
        platform::on_window([weak, shared, of, left = std::move(left)]() mutable {
            if (shared->gone) return;
            const auto state = weak.lock();
            if (state) state->finish(state->edition == of ? std::move(left) : Left{});
        });
    });
}

void Syntax::State::finish(Left left) {
    busy = false;
    for (const text::Change& change : waiting) left.todo.move(change);
    todo.add(left.todo);
    outline_old = outline_old || left.outline;
    start();
    if (!busy && outline_old) wait_for_pause();
}

void Syntax::State::wait_for_pause() {
    platform::after(kPause, [weak = weak_from_this(), before = edits] {
        const auto state = weak.lock();
        if (!state || state->edits != before) return;
        state->pausing = true;
        state->start();
    });
}

// Results describe the text as it was when the round began. Lines somebody
// changed since then keep what they have; the next round paints them.
void Syntax::State::take(std::vector<Rows> rows) {
    for (Rows& part : rows) {
        int line = part.first;
        for (std::vector<Span>& spans : part.spans) {
            int now = line++;
            const bool untouched = std::ranges::all_of(waiting, [&](const text::Change& change) {
                const bool apart = now < change.start.line || now > change.old_end.line;
                now = syntax::moved(now, change);
                return apart;
            });
            if (untouched) colours.set(now, std::move(spans));
        }
    }
    if (ready) ready();
}

void Syntax::State::take(Outline outline) {
    folds = std::move(outline.folds);
    symbols = std::move(outline.symbols);
    for (const text::Change& change : waiting) move_outline(change);
    if (ready) ready();
}

void Syntax::State::take(Tree now) {
    for (const text::Change& change : waiting) {
        const TSInputEdit edit = edit_of(change);
        if (now) ts_tree_edit(now.get(), &edit);
    }
    free_elsewhere(std::exchange(tree, std::move(now)));
}

void Syntax::State::forget(const LineSet& lines) {
    LineSet now = lines;
    for (const text::Change& change : waiting) now.move(change);
    for (const Lines& part : now.parts()) colours.forget(part);
}

// Folds and symbols go with their lines, and what was removed is gone at once: in
// a big file the next look at them waits until somebody stops typing.
void Syntax::State::move_outline(const text::Change& change) {
    // Text put in at the very start of a line pushes that line down.
    const auto line = [&](int at) {
        const bool pushed = at == change.start.line && change.start.column == 0 && change.old_end.line == at;
        return pushed ? change.new_end.line : syntax::moved(at, change);
    };
    for (Fold& fold : folds) fold = {line(fold.first_line), line(fold.last_line)};
    std::erase_if(folds, [](const Fold& fold) { return fold.first_line >= fold.last_line; });
    // Two of them can begin in one line now. The outer one comes first, and stays.
    const auto inner = std::ranges::unique(folds, {}, &Fold::first_line);
    folds.erase(inner.begin(), inner.end());
    for (Symbol& symbol : symbols) {
        symbol.first_line = line(symbol.first_line);
        symbol.last_line = line(symbol.last_line);
        symbol.name_range = {moved(symbol.name_range.start, change), moved(symbol.name_range.end, change)};
    }
    std::erase_if(symbols, [](const Symbol& symbol) { return symbol.name_range.empty(); });
}

void Syntax::State::ask(int line) {
    if (line < 0 || line >= colours.count()) return;
    if (asked.empty()) asked = {line, line + 1};
    asked = {std::min(asked.first, line), std::max(asked.last, line + 1)};
    if (std::exchange(looking, true)) return;
    // Once for the whole screen, after it was drawn.
    platform::on_window([weak = weak_from_this()] {
        if (const auto state = weak.lock()) state->look();
    });
}

void Syntax::State::look() {
    looking = false;
    const Lines lines = std::exchange(asked, {});
    shared->asked_first = lines.first;
    shared->asked_last = lines.last;
    centre = lines.first;
    for (const Lines& part : colours.unknown({lines.first - kNear, lines.last + kNear})) todo.add(part);
    start();
}

Syntax::Syntax(const Language& language, std::function<void()> ready) : m_state(std::make_shared<State>()) {
    m_state->language = &language;
    m_state->ready = std::move(ready);
}

Syntax::~Syntax() {
    m_state->shared->gone = true;
    m_state->ready = nullptr;
    // The colours and the tree of a big file take a while to free.
    platform::in_background([state = std::move(m_state)]() mutable { state = nullptr; });
}

const Language& Syntax::language() const { return *m_state->language; }

void Syntax::reset(const text::Text& text) {
    State& state = *m_state;
    ++state.edition;
    ++state.edits;
    state.text = text;
    state.fresh = true;
    state.outline_old = true;
    state.waiting.clear();
    state.todo.clear();
    state.centre = 0;
    state.colours.reset(text.line_count());
    state.folds.clear();
    state.symbols.clear();
    free_elsewhere(std::exchange(state.tree, nullptr));
    state.shared->newer = true;
    state.shared->asked_first = 0;
    state.shared->asked_last = std::min(text.line_count(), 60);
    state.start();
}

void Syntax::changed(const text::Text& now, const std::vector<text::Change>& changes) {
    State& state = *m_state;
    if (changes.empty()) return;
    state.text = now;
    ++state.edits;
    state.pausing = false;
    state.outline_old = true;
    for (const text::Change& change : changes) {
        const bool typed = change.removed == 0 && change.added > 0 && change.added <= 4;
        const std::string_view added = typed ? now.block_at(change.at) : std::string_view();
        state.colours.move(change, !added.empty() && word_sign(added.front()));
        state.move_outline(change);
        state.todo.move(change);
        state.centre = change.start.line;
        const TSInputEdit edit = edit_of(change);
        if (state.tree) ts_tree_edit(state.tree.get(), &edit);
        state.waiting.push_back(change);
    }
    state.shared->newer = true;
    state.start();
}

const std::vector<Span>& Syntax::line(int number) const {
    if (const std::vector<Span>* spans = m_state->colours.find(number)) return *spans;
    m_state->ask(number);
    return kNoSpans;
}

const std::vector<Fold>& Syntax::folds() const { return m_state->folds; }
const std::vector<Symbol>& Syntax::symbols() const { return m_state->symbols; }

std::optional<std::pair<text::Range, text::Range>> Syntax::brackets(text::Position at) const {
    return brackets_at(m_state->text, m_state->tree.get(), m_state->colours, at);
}

Kind Syntax::kind_at(text::Position at) const {
    for (const Span& span : line(at.line)) {
        if (at.column >= span.from && at.column < span.to) return span.kind;
    }
    return Kind::plain;
}

text::Range Syntax::grow(text::Range range) const { return grow_range(m_state->text, m_state->tree.get(), range); }

} // namespace guoi::syntax
