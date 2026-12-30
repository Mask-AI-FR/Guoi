// Texts that are not saved yet, kept on disk as well. After a crash or a power
// cut they are offered again. When the window closes in the usual way the
// notes go: the user has just been asked about each text.
#pragma once

#include "window/in_order.hpp"
#include "window/lifetime.hpp"
#include "window/note_folder.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace guoi::window {

class Recovery {
public:
    // `say` hears about it once when notes cannot be written.
    Recovery(std::filesystem::path above, std::function<void(std::string words, bool problem)> say);
    ~Recovery(); // the usual end: nothing stays
    Recovery(const Recovery&) = delete;
    Recovery& operator=(const Recovery&) = delete;

    // `number` stays the same for one text. Written a second after the last call.
    void typed(int number, Note note);
    void forget(int number); // it was saved, or nobody wants it
    // These texts are open again. Their old notes go once the new ones exist.
    void take_over(std::vector<std::unique_ptr<NoteFolder>> left_behind);

private:
    using Clock = std::chrono::steady_clock;
    struct Waiting {
        Note note;
        Clock::time_point first;
        Clock::time_point last;
    };
    void look_in(float seconds); // or before, when one is on its way already
    void look();
    void write(int number, Note note);

    // Shared with the helper thread that writes.
    struct Place {
        std::filesystem::path above;
        std::unique_ptr<NoteFolder> folder; // made with the first note
        bool failed = false;
    };
    std::shared_ptr<Place> m_place;
    std::function<void(std::string, bool)> m_say;
    std::map<int, Waiting> m_waiting;
    InOrder m_disk;
    std::optional<Clock::time_point> m_next_look;
    bool m_complained = false;
    Lifetime m_lifetime;
};

} // namespace guoi::window
