#include "complete/session.hpp"

#include <algorithm>
#include <utility>

namespace guoi::complete {

namespace {

constexpr std::size_t kMostRows = 200;

std::string line_before(const text::Text& text, text::Position at) {
    std::string line = text.line(at.line);
    line.resize(std::min(line.size(), static_cast<std::size_t>(at.column)));
    return line;
}

} // namespace

Session::Session(Question question, text::Position begin, std::vector<std::shared_ptr<Source>> sources, std::function<void()> changed)
    : m_question(std::move(question)), m_by_sign(m_question.trigger != 0), m_begin(begin), m_caret(m_question.at), m_before(line_before(m_question.text, m_caret)),
      m_spot(spot_at(m_question.text, begin, *m_question.language)),
      m_nearby(words_near(m_question.text, m_caret, name_signs(*m_question.language))), m_changed(std::move(changed)) {
    m_spot.path = m_question.path;
    m_spot.word = m_question.word;
    for (std::shared_ptr<Source>& source : sources) m_shelves.push_back({std::move(source), {}, false, false, {}, {}, 0});
}

void Session::ask() {
    for (Shelf& shelf : m_shelves) ask(shelf);
}

void Session::ask(Shelf& shelf) {
    shelf.waiting = true;
    shelf.asked_with = m_spot.word;
    const int turn = ++shelf.turn;
    const auto index = static_cast<std::size_t>(&shelf - m_shelves.data());
    shelf.source->ask(m_question, [weak = weak_from_this(), index, turn](Answer answer) {
        if (const auto self = weak.lock()) self->take_answer(index, turn, std::move(answer));
    });
}

void Session::take_answer(std::size_t index, int turn, Answer answer) {
    Shelf& shelf = m_shelves[index];
    if (turn != shelf.turn) return;
    shelf.waiting = false;
    shelf.told_for = shelf.asked_with;
    shelf.partial = answer.partial;
    // The list shows the old ones until it has heard of the new, and looks up
    // which of them is chosen.
    const std::vector<Candidate> shown = std::exchange(shelf.items, {});
    shelf.items.reserve(answer.items.size());
    for (Item& item : answer.items) {
        Candidate candidate;
        candidate.letters = letters_of(item.filter.empty() ? item.label : item.filter);
        candidate.item = std::move(item);
        candidate.trust = Trust::server;
        shelf.items.push_back(std::move(candidate));
    }
    set_typed(shelf.items);
    // Letters were typed while it was thinking, and it had not told everything.
    if (shelf.partial && shelf.told_for != m_spot.word) ask(shelf);
    m_changed();
}

void Session::typed(const text::Text& now, text::Position caret) {
    m_caret = caret;
    m_before = line_before(now, caret);
    m_spot.word = m_before.substr(std::min(m_before.size(), static_cast<std::size_t>(m_begin.column)));
    m_question.text = now;
    m_question.at = caret;
    m_question.word = m_spot.word;
    m_waited = false;
    if (!m_spot.word.empty()) m_question.trigger = 0;
    for (Shelf& shelf : m_shelves) {
        set_typed(shelf.items);
        if (shelf.partial && !shelf.waiting) ask(shelf);
    }
}

std::string Session::typed_for(const Item& item) const {
    if (!item.replaces || item.replaces->start == m_begin || item.replaces->start.line != m_caret.line) return m_spot.word;
    return m_before.substr(std::min(m_before.size(), static_cast<std::size_t>(std::max(0, item.replaces->start.column))));
}

void Session::set_typed(std::vector<Candidate>& items) const {
    for (Candidate& candidate : items) {
        candidate.typed = typed_for(candidate.item);
        candidate.lead = candidate.typed.size() - std::min(candidate.typed.size(), m_spot.word.size());
    }
}

bool Session::waiting() const {
    return std::any_of(m_shelves.begin(), m_shelves.end(), [](const Shelf& shelf) { return shelf.waiting; });
}

// While the next answer may come any moment, the last one still counts: rows
// that change places twice for one letter are restless.
bool Session::told_about_word(const Shelf& shelf) const {
    return !shelf.items.empty() && (!m_waited || !shelf.partial || shelf.told_for == m_spot.word);
}

std::vector<Row> Session::rows() {
    std::vector<Row> out;
    for (Shelf& shelf : m_shelves) add_fitting(out, shelf.items, m_nearby);
    const bool answered = std::any_of(m_shelves.begin(), m_shelves.end(), [](const Shelf& shelf) { return !shelf.items.empty(); });
    m_own = own_items(m_spot, m_nearby, answered);
    add_fitting(out, m_own, m_nearby);
    m_word_exists = std::erase_if(out, [](const Row& row) { return row.candidate->trust == Trust::word && is_whole(*row.candidate); }) > 0;
    const bool told = std::any_of(m_shelves.begin(), m_shelves.end(), [this](const Shelf& shelf) { return told_about_word(shelf); });
    const bool helped = std::any_of(out.begin(), out.end(), [](const Row& row) { return row.candidate->trust == Trust::server; });
    if (told && helped) doubt_words(out);
    // Nobody who just typed a dot looks for "__class__". One letter more, or
    // Ctrl+Space, brings these names too.
    if (m_by_sign && m_spot.word.empty()) put_away_inner_names(out);
    put_in_order(out, kMostRows);
    return out;
}

text::Range Session::replaced_by(const Item& item) const {
    text::Range out{m_begin, m_caret};
    if (!item.replaces || item.replaces->start.line != m_caret.line) return out;
    out.start = std::min(item.replaces->start, m_caret);
    return out;
}

int Session::shelf_of(const Candidate& candidate) const {
    for (std::size_t index = 0; index < m_shelves.size(); ++index) {
        const std::vector<Candidate>& items = m_shelves[index].items;
        if (!items.empty() && &candidate >= items.data() && &candidate < items.data() + items.size()) return static_cast<int>(index);
    }
    return -1;
}

void Session::ask_about(Candidate& candidate, std::function<void()> known) {
    const int found = shelf_of(candidate);
    if (candidate.asked || found < 0) return;
    candidate.asked = true;
    const auto index = static_cast<std::size_t>(found);
    const auto place = static_cast<std::size_t>(&candidate - m_shelves[index].items.data());
    const int turn = m_shelves[index].turn;
    m_shelves[index].source->complete_item(candidate.item, [weak = weak_from_this(), index, place, turn, known = std::move(known)](Item full) {
        const auto self = weak.lock();
        if (!self || self->m_shelves[index].turn != turn || place >= self->m_shelves[index].items.size()) return;
        Candidate& waited = self->m_shelves[index].items[place];
        waited.item.about = std::move(full.about);
        waited.item.also = std::move(full.also);
        if (!full.detail.empty()) waited.item.detail = std::move(full.detail);
        if (!full.signature.empty()) waited.item.signature = std::move(full.signature);
        waited.known = true;
        known();
    });
}

void Session::ask_late(const Candidate& candidate, std::function<void(Item)> answer) const {
    const int found = shelf_of(candidate);
    if (found >= 0) m_shelves[static_cast<std::size_t>(found)].source->complete_item(candidate.item, std::move(answer));
}

} // namespace guoi::complete
