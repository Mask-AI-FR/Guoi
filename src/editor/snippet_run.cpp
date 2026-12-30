#include "editor/snippet_run.hpp"

#include "editor/places.hpp"

#include <algorithm>
#include <optional>

namespace guoi::editor {

namespace {
// The order of the visit: 1, 2, 3 and at the end 0.
int rank(int number) { return number == 0 ? 1 << 30 : number; }
} // namespace

void SnippetRun::start(std::vector<SnippetPlace> places) {
    m_places = std::move(places);
    if (m_places.empty()) return;
    m_number = std::min_element(m_places.begin(), m_places.end(), [](const SnippetPlace& a, const SnippetPlace& b) { return rank(a.number) < rank(b.number); })->number;
}

void SnippetRun::follow(const std::vector<text::Change>& changes) {
    if (!active()) return;
    for (const text::Change& change : changes) follow(change);
}

// Two places can touch. What is typed belongs to the one the caret is in, so
// those before it stay where they are and those after it move on.
void SnippetRun::follow(const text::Change& change) {
    const auto typed_into = std::find_if(m_places.begin(), m_places.end(), [&](const SnippetPlace& place) {
        return place.number == m_number && place.from <= change.at && change.at <= place.to;
    });
    for (auto place = m_places.begin(); place != m_places.end(); ++place) {
        Stick from = Stick::behind;
        Stick to = Stick::before;
        if (place == typed_into) std::swap(from, to);
        else if (place->from == place->to) from = to = place < typed_into && typed_into != m_places.end() ? Stick::before : Stick::behind;
        place->from = moved(place->from, change, from);
        place->to = std::max(place->from, moved(place->to, change, to));
    }
}

bool SnippetRun::all_inside(const std::vector<Cursor>& cursors, int number) const {
    return std::all_of(cursors.begin(), cursors.end(), [&](const Cursor& cursor) {
        return std::any_of(m_places.begin(), m_places.end(), [&](const SnippetPlace& place) {
            return place.number == number && place.from <= cursor.from() && cursor.to() <= place.to;
        });
    });
}

void SnippetRun::check(const std::vector<Cursor>& cursors) {
    if (!active() || all_inside(cursors, m_number)) return;
    const auto other = std::find_if(m_places.begin(), m_places.end(), [&](const SnippetPlace& place) { return all_inside(cursors, place.number); });
    if (other == m_places.end() || other->number == 0) return stop();
    m_number = other->number; // a click into another place: Tab goes on from there
}

bool SnippetRun::collapsed() const {
    return std::all_of(m_places.begin(), m_places.end(), [this](const SnippetPlace& place) { return place.from == m_places.front().from && place.to == place.from; });
}

std::vector<Cursor> SnippetRun::here() const {
    std::vector<Cursor> out;
    for (const SnippetPlace& place : m_places) {
        if (place.number == m_number) out.push_back({place.from, place.to});
    }
    return out;
}

std::vector<Cursor> SnippetRun::step(bool back) {
    std::optional<int> next;
    for (const SnippetPlace& place : m_places) {
        const int distance = back ? rank(m_number) - rank(place.number) : rank(place.number) - rank(m_number);
        if (distance <= 0) continue;
        if (!next || distance < (back ? rank(m_number) - rank(*next) : rank(*next) - rank(m_number))) next = place.number;
    }
    if (!next) return {};
    m_number = *next;
    std::vector<Cursor> out = here();
    if (m_number == 0) stop();
    return out;
}

} // namespace guoi::editor
