#include "window/recovery.hpp"

#include "platform/tasks.hpp"

#include <algorithm>
#include <utility>

namespace guoi::window {

namespace {

constexpr float kPause = 1;
// Somebody who never stops typing is safe too: this much is lost at most.
constexpr float kLongestWait = 2;
// A big text goes to disk less often.
constexpr float kWaitOfBig = 10;
constexpr std::size_t kBig = 5u << 20;

} // namespace

Recovery::Recovery(std::filesystem::path above, std::function<void(std::string, bool)> say)
    : m_place(std::make_shared<Place>()), m_say(std::move(say)) {
    m_place->above = std::move(above);
}

Recovery::~Recovery() {
    m_disk.finish();
    if (m_place->folder) m_place->folder->remove_all();
}

void Recovery::typed(int number, Note note) {
    const Clock::time_point now = Clock::now();
    const auto [found, fresh] = m_waiting.try_emplace(number);
    Waiting& waiting = found->second;
    waiting.note = std::move(note);
    waiting.last = now;
    if (fresh) waiting.first = now;
    look_in(kPause);
}

// Only the newest look counts. It comes before the one it replaces, which may
// have been meant for a big text, and then looks at everything that waits.
void Recovery::look_in(float seconds) {
    const Clock::time_point at = Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<float>(seconds));
    if (m_next_look && *m_next_look <= at) return;
    m_next_look = at;
    platform::after(seconds, m_lifetime.guard([this, at] {
        if (m_next_look == at) look();
    }));
}

void Recovery::look() {
    m_next_look.reset();
    const Clock::time_point now = Clock::now();
    float next = 0;
    for (auto entry = m_waiting.begin(); entry != m_waiting.end();) {
        Waiting& waiting = entry->second;
        const float quiet = std::chrono::duration<float>(now - waiting.last).count();
        const float whole = std::chrono::duration<float>(now - waiting.first).count();
        const bool big = waiting.note.text.size() > kBig;
        const float left = big ? kWaitOfBig - whole : std::min(kPause - quiet, kLongestWait - whole);
        if (left <= 0.02f) {
            write(entry->first, std::move(waiting.note));
            entry = m_waiting.erase(entry);
            continue;
        }
        next = next == 0 ? left : std::min(next, left);
        ++entry;
    }
    if (next > 0) look_in(next);
}

void Recovery::write(int number, Note note) {
    const auto complain = m_lifetime.guard([this] {
        // Fails open: typing and saving still work, only the safety net is missing.
        if (std::exchange(m_complained, true)) return;
        m_say("Guoi cannot keep a copy of unsaved text. Save often.", true);
    });
    m_disk.add([place = m_place, number, note = std::move(note), complain] {
        if (!place->folder) place->folder = NoteFolder::make(place->above);
        if (place->folder && place->folder->write(number, note)) return;
        place->failed = true;
        platform::on_window(complain);
    });
}

void Recovery::forget(int number) {
    m_waiting.erase(number);
    m_disk.add([place = m_place, number] {
        if (place->folder) place->folder->remove(number);
    });
}

void Recovery::take_over(std::vector<std::unique_ptr<NoteFolder>> left_behind) {
    for (auto& [number, waiting] : std::exchange(m_waiting, {})) write(number, std::move(waiting.note));
    const auto old = std::make_shared<std::vector<std::unique_ptr<NoteFolder>>>(std::move(left_behind));
    m_disk.add([old, place = m_place] {
        // The old notes are the only copy when the new ones could not be written.
        if (!place->failed) {
            for (const auto& folder : *old) folder->remove_read();
        }
        old->clear();
    });
}

} // namespace guoi::window
