#include "editor/finding.hpp"

#include "editor/pane.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <utility>

namespace guoi::editor {

namespace {

constexpr std::size_t kAtOnce = 256 * 1024;      // bytes searched while the user waits: below a millisecond
constexpr std::size_t kMostMoves = 5'000'000;    // places times edits: about 5 milliseconds
constexpr double kLong = 0.4;                    // seconds

void move_places(std::vector<Found>& places, const text::Change& change) {
    const std::size_t end = change.at + change.removed;
    const auto touched = std::partition_point(places.begin(), places.end(), [&](const Found& one) { return one.to <= change.at; });
    const auto behind = std::partition_point(touched, places.end(), [&](const Found& one) { return one.from < end; });
    for (auto place = places.erase(touched, behind); place != places.end(); ++place) {
        place->from = place->from - change.removed + change.added;
        place->to = place->to - change.removed + change.added;
    }
}

} // namespace

Finding::~Finding() {
    if (m_running) *m_running = true;
}

void Finding::look_for(text::SearchFor wanted) {
    if (wanted == m_wanted) return;
    m_wanted = std::move(wanted);
    if (m_running) *m_running = true; // nobody waits for the old words any more
    outdated();
}

void Finding::outdated() {
    m_ready = false;
    ++m_version;
}

std::optional<std::size_t> Finding::at(const Cursor& cursor) const {
    const std::vector<Found>& list = m_places.list;
    const Found wanted{cursor.from(), cursor.to()};
    const auto found = std::partition_point(list.begin(), list.end(), [&](const Found& one) { return one.from < wanted.from; });
    if (found == list.end() || *found != wanted) return std::nullopt;
    return static_cast<std::size_t>(found - list.begin());
}

bool Finding::takes_long() const { return m_running && Pane::now() - m_since > kLong; }

void Finding::refresh(Pane& pane) {
    if (m_ready || m_running) return;
    // A pattern can be slow even in a short text.
    const bool quick = !m_wanted.pattern && pane.text().size() <= kAtOnce;
    if (quick || m_wanted.words.empty()) return take(pane, places_of(pane.text(), m_wanted));
    m_running = std::make_shared<std::atomic<bool>>(false);
    m_since = Pane::now();
    platform::in_background([text = pane.text(), wanted = m_wanted, stop = m_running] { return places_of(text, wanted, stop); },
                            pane.callback([version = m_version](Pane& at, Places places) { at.finding.came(at, version, std::move(places)); }));
}

void Finding::came(Pane& pane, std::uint64_t version, Places places) {
    m_running.reset();
    platform::repaint();
    if (version == m_version) take(pane, std::move(places));
    else refresh(pane);
}

void Finding::take(Pane& pane, Places places) {
    m_places = std::move(places);
    m_ready = true;
    if (const auto then = std::exchange(m_then, {})) then(pane);
}

void Finding::when_ready(Pane& pane, std::function<void(Pane&)> then) {
    if (m_ready) return then(pane);
    m_then = std::move(then);
    refresh(pane);
}

void Finding::follow(const std::vector<text::Change>& changes) {
    // Too much to do between two keys: they come back with the next search.
    if (changes.size() * m_places.list.size() > kMostMoves) m_places.list.clear();
    for (const text::Change& change : changes) move_places(m_places.list, change);
    outdated();
}

} // namespace guoi::editor
