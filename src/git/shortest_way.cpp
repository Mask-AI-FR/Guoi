#include "git/shortest_way.hpp"

#include <cstdlib>

namespace guoi::git {

int ShortestWay::step(const std::vector<int>& reached, int at, bool lowest, bool highest) {
    const bool down = lowest || (!highest && reached[index(at - 1)] < reached[index(at + 1)]);
    return down ? reached[index(at + 1)] : reached[index(at - 1)] + 1;
}

// Diagonal k holds the places where before - now == k, from the start of
// the part. `m_forward[k]` is how far down `before` the search got there.
ShortestWay::Middle ShortestWay::find_middle(const Part& part) {
    const int height = part.before_end - part.before;
    const int width = part.now_end - part.now;
    const int shift = height - width;
    const int offset = static_cast<int>(m_forward.size() / 2);
    const bool odd = (shift & 1) != 0;
    m_forward[index(offset + 1)] = 0;
    m_backward[index(offset + 1)] = 0;
    for (int far = 0; far <= (height + width + 1) / 2; ++far) {
        m_steps_left -= far + 1;
        if (m_steps_left < 0) return {};
        for (int k = -far; k <= far; k += 2) {
            const int x = step(m_forward, offset + k, k == -far, k == far);
            int end = x;
            while (end < height && end - k < width && m_before[index(part.before + end)] == m_now[index(part.now + end - k)]) ++end;
            m_forward[index(offset + k)] = end;
            m_steps_left -= end - x;
            const int other = shift - k;
            if (odd && std::abs(other) < far && end + m_backward[index(offset + other)] >= height) return {true, part.before + end, part.now + end - k};
        }
        for (int k = -far; k <= far; k += 2) {
            const int x = step(m_backward, offset + k, k == -far, k == far);
            int end = x;
            while (end < height && end - k < width && m_before[index(part.before_end - 1 - end)] == m_now[index(part.now_end - 1 - end + k)]) ++end;
            m_backward[index(offset + k)] = end;
            m_steps_left -= end - x;
            const int other = shift - k;
            if (!odd && std::abs(other) <= far && end + m_forward[index(offset + other)] >= height) return {true, part.before_end - end, part.now_end - end + k};
        }
    }
    return {};
}

} // namespace guoi::git
