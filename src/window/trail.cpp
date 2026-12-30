#include "window/trail.hpp"

#include <cstdlib>

namespace guoi::window {

namespace {

constexpr std::size_t kLongest = 100;

// Two places a few lines apart are the same place for somebody who reads.
bool close_by(const Spot& a, const Spot& b) { return a.path == b.path && std::abs(a.at.line - b.at.line) < 5; }

void remember(std::vector<Spot>& spots, const Spot& spot) {
    if (spot.path.empty()) return;
    if (!spots.empty() && close_by(spots.back(), spot)) spots.pop_back();
    spots.push_back(spot);
    if (spots.size() > kLongest) spots.erase(spots.begin());
}

std::optional<Spot> step(std::vector<Spot>& from, std::vector<Spot>& to, const Spot& now) {
    while (!from.empty()) {
        Spot spot = std::move(from.back());
        from.pop_back();
        if (close_by(spot, now)) continue;
        remember(to, now);
        return spot;
    }
    return std::nullopt;
}

} // namespace

void Trail::leave(const Spot& from) {
    remember(m_behind, from);
    m_ahead.clear();
}

std::optional<Spot> Trail::back(const Spot& now) { return step(m_behind, m_ahead, now); }
std::optional<Spot> Trail::forward(const Spot& now) { return step(m_ahead, m_behind, now); }

} // namespace guoi::window
