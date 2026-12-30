#include "window/shown_keys.hpp"

namespace guoi::window {

ShownKeys::ShownKeys(const std::vector<keys::Command>& commands) {
    for (const keys::Command& command : commands) {
        if (!command.chords.empty()) m_keys.try_emplace(command.id, keys::shown(command.chords.front()));
    }
}

std::string ShownKeys::of(std::string_view command) const {
    const auto found = m_keys.find(command);
    return found == m_keys.end() ? std::string() : found->second;
}

std::string ShownKeys::tip(std::string_view words, std::string_view command) const {
    const std::string keys = of(command);
    std::string out(words);
    if (!keys.empty()) out += " (" + keys + ")";
    return out;
}

} // namespace guoi::window
