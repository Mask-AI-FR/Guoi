// The core of the line difference: a shortest way from one list of numbers to
// another.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace guoi::git {

struct Part { // of both texts, ends not included
    int before = 0;
    int before_end = 0;
    int now = 0;
    int now_end = 0;
    [[nodiscard]] bool one_side() const { return before == before_end || now == now_end; }
    [[nodiscard]] int size() const { return before_end - before + now_end - now; }
};

// Myers' search for a shortest way from one list to the other, in little
// memory: it finds the middle of the way from both ends at once, then does the
// same with each half.
class ShortestWay {
public:
    ShortestWay(std::span<const int> before, std::span<const int> now, std::int64_t& steps_left)
        : m_before(before), m_now(now), m_steps_left(steps_left) {
        const std::size_t size = 2 * (before.size() + now.size()) + 3;
        m_forward.resize(size);
        m_backward.resize(size);
    }

    // Calls `match(i, j)` for each pair of equal lines on the way.
    template <class Match>
    void walk(Part part, const Match& match) {
        while (!part.one_side() && m_before[index(part.before)] == m_now[index(part.now)]) match(part.before++, part.now++);
        while (!part.one_side() && m_before[index(part.before_end - 1)] == m_now[index(part.now_end - 1)]) match(--part.before_end, --part.now_end);
        if (part.one_side()) return;
        const Middle middle = find_middle(part);
        if (!middle.found) return;
        walk({part.before, middle.before, part.now, middle.now}, match);
        walk({middle.before, part.before_end, middle.now, part.now_end}, match);
    }

private:
    struct Middle {
        bool found = false;
        int before = 0;
        int now = 0;
    };

    static std::size_t index(int at) { return static_cast<std::size_t>(at); }

    // How far somebody gets in `reached` with one more line taken or left out.
    static int step(const std::vector<int>& reached, int at, bool lowest, bool highest);
    Middle find_middle(const Part& part);
    // One round each, with `far` lines taken or left out: from the start of the
    // part, and from its end. The middle is where the two meet.
    Middle search_forward(const Part& part, int far);
    Middle search_backward(const Part& part, int far);

    std::span<const int> m_before;
    std::span<const int> m_now;
    std::int64_t& m_steps_left;
    std::vector<int> m_forward;
    std::vector<int> m_backward;
};

} // namespace guoi::git
