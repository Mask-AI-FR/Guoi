#include "complete/completer.hpp"

#include "complete/list_view.hpp"
#include "complete/session.hpp"
#include "complete/snippet_text.hpp"
#include "complete/snippets.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <cctype>
#include <unordered_set>

namespace guoi::complete {

namespace {

constexpr std::string_view kCard = "suggestions";
constexpr int kPage = 8;
// Long enough for the colours of a new letter to be known, so that no list
// flashes up in a comment, and too short to be noticed.
constexpr float kFirstLook = 0.04f;
// A language server that answers within this time gives one complete list
// instead of a list that changes.
constexpr float kPatience = 0.08f;
// Nobody has read a list that is younger than this, so a better row may still
// take the first place. Later nothing moves under the eye.
constexpr float kGlance = 0.12f;
// Some servers tell a type only when asked for it. All rows in sight get theirs
// once nobody types or scrolls for this long.
constexpr float kRest = 0.12f;

// In running text a list that opens by itself is in the way.
bool is_prose(const syntax::Language& language) {
    static const std::unordered_set<std::string_view> prose = {"plaintext", "markdown", "latex", "bibtex",     "csv",
                                                               "tsv",       "diff",     "ignore", "git-commit", "git-rebase"};
    return prose.contains(language.id);
}

bool begins_name(char c) { return in_name(c, {}) && std::isdigit(static_cast<unsigned char>(c)) == 0; }

} // namespace

struct Completer::State : std::enable_shared_from_this<Completer::State> {
    editor::View& view;
    editor::Document& document;
    const syntax::Language& language;
    std::string path;
    std::vector<std::shared_ptr<Source>> sources;
    bool automatic = true;

    std::shared_ptr<Session> session; // while a word is being typed, shown or not
    bool by_hand = false;             // Ctrl+Space
    bool dismissed = false;           // Escape: closed for this word
    bool patient = false;             // still waiting for the first full answer
    bool touched = false;             // the arrows were used
    bool settled = false;             // the list was there long enough to be read
    bool shown = false;
    List list;
    int looks = 0;             // only the newest look at all rows counts...
    int glances = 0;           // ...and only the time since the last letter
    std::uint64_t version = 0; // of the text the session knows

    State(editor::View& v, editor::Document& d, const syntax::Language& l, std::string p) : view(v), document(d), language(l), path(std::move(p)) {}

    // ── opening ──────────────────────────────────────────────────────────────
    void begin(char trigger, bool hand) {
        end();
        const text::Position caret = view.caret();
        const text::Position start = trigger ? caret : name_start(document.text(), caret, name_signs(language));
        Question question{path, &language, document.text(), caret, {}, trigger};
        question.word = document.text().slice(document.text().offset(start), document.text().offset(caret));
        by_hand = hand;
        patient = true;
        version = document.version();
        const auto weak = weak_from_this();
        session = std::make_shared<Session>(std::move(question), start, sources, [weak] {
            if (const auto self = weak.lock()) self->refresh(false);
        });
        session->ask();
        platform::after(kFirstLook, [weak, mine = std::weak_ptr(session)] {
            const auto self = weak.lock();
            if (self && self->session && self->session == mine.lock()) self->first_look();
        });
    }

    void first_look() {
        if (!by_hand && !welcome_here()) return end();
        if (!session->waiting()) return stop_waiting();
        platform::after(kPatience - kFirstLook, [weak = weak_from_this(), mine = std::weak_ptr(session)] {
            const auto self = weak.lock();
            if (self && self->session && self->session == mine.lock()) self->stop_waiting();
        });
    }

    void stop_waiting() {
        patient = false;
        refresh(false);
    }

    // No list by itself in comments; in texts only after a sign that asks for
    // it, such as the quote of an import.
    [[nodiscard]] bool welcome_here() const {
        const text::Position start = session->begin();
        const auto unwelcome = [this](text::Position at) {
            const syntax::Kind kind = kind_at(at);
            return kind == syntax::Kind::comment || kind == syntax::Kind::number || (kind == syntax::Kind::string && !session->by_sign());
        };
        if (!session->word().empty() && unwelcome(start)) return false;
        return start.column == 0 || !unwelcome({start.line, start.column - 1});
    }

    [[nodiscard]] syntax::Kind kind_at(text::Position at) const { return view.syntax().kind_at(at); }

    void end() {
        session.reset();
        dismissed = false;
        hide();
    }

    // ── what is shown ────────────────────────────────────────────────────────
    void hide() {
        list = List{};
        touched = false;
        if (!std::exchange(shown, false)) return;
        view.hide_card(kCard);
        platform::repaint();
    }

    // The first list waits for everybody. One that is shown never does: an
    // answer takes the place of the one before, and the rows point into it.
    [[nodiscard]] bool is_due() const { return session && !dismissed && (!patient || shown || !session->waiting()); }

    // The row somebody went to stays, and so does the one that was read when
    // only another source answered.
    [[nodiscard]] bool keeps_row(bool typed) const { return shown && !list.rows.empty() && (touched || (settled && !typed)); }

    // `typed`: a letter came or went, so the best row is chosen again.
    // Otherwise another source answered, and then what one has read stays.
    void refresh(bool typed) {
        if (!is_due()) return;
        const bool hold = keeps_row(typed);
        const Item kept = hold ? chosen().candidate->item : Item{};
        const float width = list.width;
        list.rows = session->rows();
        const bool nothing_new = list.rows.size() == 1 && is_whole(*list.rows.front().candidate);
        if (list.rows.empty() || nothing_new) return show_nothing();
        const int before = std::exchange(list.chosen, 0);
        if (hold) list.chosen = typed ? std::max(0, find_row(list.rows, kept)) : hold_in_place(list.rows, kept, before);
        if (typed || !shown) settle_soon();
        // Growing is fine, but a list that gets narrower while typing is restless.
        list.width = std::max(width, list_width(list.rows));
        list.reveal = true;
        show();
        look_closer();
        look_at_all();
    }

    void settle_soon() {
        settled = false;
        platform::after(kGlance, [weak = weak_from_this(), turn = ++glances] {
            const auto self = weak.lock();
            if (!self || self->glances != turn || !self->shown || !self->session) return;
            if (self->session->waiting()) {
                self->session->stop_waiting();
                self->refresh(false);
            }
            self->settled = true;
        });
    }

    void show_nothing() {
        const bool say_so = by_hand && list.rows.empty() && !session->waiting();
        hide();
        if (!say_so) return;
        list.empty = "Nothing to suggest here";
        list.width = 200;
        show();
    }

    void show() {
        shown = true;
        editor::Card card;
        card.at = session->begin();
        card.width = list.width;
        card.height = list_height(list);
        card.shift = -kListInset;
        card.build = [weak = weak_from_this()](bamboo::Ui& ui) {
            const auto self = weak.lock();
            if (!self || !self->shown) return bamboo::div();
            const int first = self->list.first;
            bamboo::Element out = draw_list(ui, self->list, [weak](int index) {
                const auto again = weak.lock();
                if (again && index < static_cast<int>(again->list.rows.size())) again->take(index);
            });
            if (self->list.first != first) self->look_at_all(); // scrolled
            return out;
        };
        view.show_card(kCard, std::move(card));
        platform::repaint();
    }

    [[nodiscard]] const Row& chosen() const { return list.rows[static_cast<std::size_t>(list.chosen)]; }

    void explain(Candidate& candidate) {
        session->ask_about(candidate, [weak = weak_from_this()] {
            const auto self = weak.lock();
            if (self && self->shown) platform::repaint();
        });
    }

    // Has the server explain the chosen row, but not every row one passes.
    void look_closer() {
        platform::after(kFirstLook, [weak = weak_from_this(), mine = std::weak_ptr(session), text = text_of(chosen().candidate->item)] {
            const auto self = weak.lock();
            if (!self || !self->shown || self->session != mine.lock() || self->list.rows.empty()) return;
            if (text_of(self->chosen().candidate->item) == text) self->explain(*self->chosen().candidate);
        });
    }

    void look_at_all() {
        platform::after(kRest, [weak = weak_from_this(), turn = ++looks] {
            const auto self = weak.lock();
            if (!self || self->looks != turn || !self->shown || !self->session) return;
            const auto count = static_cast<int>(self->list.rows.size());
            for (int at = self->list.first; at < std::min(count, self->list.first + kPage); ++at) {
                Candidate& candidate = *self->list.rows[static_cast<std::size_t>(at)].candidate;
                if (candidate.item.detail.empty()) self->explain(candidate);
            }
        });
    }

    // ── choosing ─────────────────────────────────────────────────────────────
    void move(int by) {
        const int count = static_cast<int>(list.rows.size());
        const int wanted = list.chosen + by;
        if (by == 1 || by == -1) list.chosen = (wanted + count) % count; // round the end
        else list.chosen = std::clamp(wanted, 0, count - 1);
        list.reveal = true;
        touched = true;
        platform::repaint();
        look_closer();
    }

    void take(int index) {
        const Candidate& candidate = *list.rows[static_cast<std::size_t>(index)].candidate;
        const Item item = candidate.item;
        text::Range replaced = session->replaced_by(item);
        if (document.cursors().size() == 1) replaced.end = end_of(replaced.end, item);
        const std::string world_name = path.substr(path.rfind('/') + 1);
        const std::string snippet = item.snippet ? simple_snippet(text_of(item), {world_name, {}}) : as_snippet(text_of(item));
        const bool late = candidate.trust == Trust::server && !candidate.known;
        const auto from = session;
        const int line = replaced.start.line;
        if (late) from->ask_late(candidate, [weak = weak_from_this(), line](const Item& full) {
            if (const auto self = weak.lock()) self->add_late(full, line);
        });
        end();
        view.insert_snippet(replaced, snippet, item.also);
        view.focus();
        if (item.again) begin(0, true);
    }

    // In "pri|ce" the word "price" takes the place of the whole, not "pricece".
    [[nodiscard]] text::Position end_of(text::Position caret, const Item& item) const {
        const text::Position end = name_end(document.text(), caret, name_signs(language));
        const std::string rest = document.text().slice(document.text().offset(caret), document.text().offset(end));
        return !rest.empty() && name_of(item.label).ends_with(rest) ? end : caret;
    }

    // An import the server told only after the suggestion was in the text. Below
    // or at that line its places may be wrong by now, so it is left out then.
    void add_late(const Item& full, int line) {
        std::vector<text::Edit> edits;
        for (const auto& [range, words] : full.also) {
            if (range.end.line >= line) return;
            const std::size_t at = document.text().offset(range.start);
            edits.push_back({at, document.text().offset(range.end) - at, words});
        }
        document.apply(std::move(edits), {}, true);
        platform::repaint();
    }

    // The word is there already: Enter then means a new line.
    [[nodiscard]] bool word_is_whole() const {
        const std::string& word = session->word();
        return session->word_exists() || (!word.empty() && std::any_of(list.rows.begin(), list.rows.end(), [&word](const Row& row) { return name_of(row.candidate->item.label) == word; }));
    }

    // ── following the caret ──────────────────────────────────────────────────
    // The caret is in the word of the list, behind a letter of it at least. A
    // sign that asks for the list, and a list asked for by hand, need no letter.
    [[nodiscard]] bool still_in_word(text::Position caret) const {
        const text::Position start = session->begin();
        return caret.line == start.line && caret.column >= start.column && (caret.column > start.column || session->by_sign() || by_hand) &&
               view.selection().empty() && name_start(document.text(), caret, name_signs(language)) <= start;
    }

    // Narrows the list, or ends it when the caret left the word.
    void follow() {
        if (!session) return;
        const text::Position caret = view.caret();
        if (document.version() == version && caret == session->caret()) return;
        const bool only_moved = document.version() == version;
        version = document.version();
        if (only_moved || !still_in_word(caret)) return end();
        session->typed(document.text(), caret);
        if (!by_hand && !patient && !session->by_sign() && kind_at(session->begin()) == syntax::Kind::comment) return end();
        refresh(true);
    }

    void typed(char last) {
        follow();
        if (session || !automatic || std::isspace(static_cast<unsigned char>(last)) != 0) return;
        const auto asks = [&](const auto& source) { return source->triggers(language).find(last) != std::string::npos; };
        if (!in_name(last, {}) && std::any_of(sources.begin(), sources.end(), asks)) return begin(last, false);
        if (!in_name(last, name_signs(language)) || is_prose(language)) return;
        const text::Position start = name_start(document.text(), view.caret(), name_signs(language));
        const std::string line = document.text().line(start.line);
        if (start.column < static_cast<int>(line.size()) && begins_name(line[static_cast<std::size_t>(start.column)])) begin(0, false);
    }
};

Completer::Completer(editor::View& view, editor::Document& document, const syntax::Language& language, std::string path)
    : m_state(std::make_shared<State>(view, document, language, std::move(path))) {
    load_snippets();
}

Completer::~Completer() { m_state->end(); }

void Completer::add(std::shared_ptr<Source> source) { m_state->sources.push_back(std::move(source)); }
void Completer::set_path(std::string path) { m_state->path = std::move(path); }
void Completer::set_automatic(bool on) { m_state->automatic = on; }
void Completer::open() { m_state->begin(0, true); }
void Completer::close() { m_state->end(); }
bool Completer::is_open() const { return m_state->shown; }

bool Completer::before_key(int key, int mods) {
    State& state = *m_state;
    if (key == ' ' && mods == keys::kCtrl) return (open(), true);
    if (!state.shown || mods != 0) return false;
    if (key == keys::kEscape) {
        state.dismissed = true;
        state.hide();
        return true;
    }
    if (state.list.rows.empty()) return false;
    switch (key) {
    case keys::kUp: state.move(-1); return true;
    case keys::kDown: state.move(1); return true;
    case keys::kPageUp: state.move(-kPage); return true;
    case keys::kPageDown: state.move(kPage); return true;
    case keys::kTab: state.take(state.list.chosen); return true;
    case keys::kEnter: case keys::kNumberPadEnter:
        if (!state.touched && state.word_is_whole()) return (state.end(), false);
        state.take(state.list.chosen);
        return true;
    default: return false;
    }
}

void Completer::on_typed(std::string_view typed) {
    if (!typed.empty()) m_state->typed(typed.back());
}

void Completer::on_moved() { m_state->follow(); }

std::vector<keys::Command> Completer::commands() {
    keys::Command show;
    show.id = "editor.suggest";
    show.title = "Show suggestions";
    show.chords = keys::chords({"Ctrl+Space"});
    show.run = [weak = std::weak_ptr(m_state)] {
        if (const auto state = weak.lock()) state->begin(0, true);
    };
    show.focus = keys::Focus::code;
    return {show};
}

} // namespace guoi::complete
