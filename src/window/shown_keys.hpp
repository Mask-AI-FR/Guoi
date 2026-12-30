// The keys of every command as they are at this moment, in the way people read
// them. Tips, menus and hints take them from here, so a shortcut somebody
// changed in the settings is never shown with its old keys.
#pragma once

#include "keys/keys.hpp"

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::window {

class ShownKeys {
public:
    ShownKeys() = default;
    explicit ShownKeys(const std::vector<keys::Command>& commands);

    // "Ctrl K"; empty when the command has no keys or cannot be used now.
    [[nodiscard]] std::string of(std::string_view command) const;
    // "Files (Ctrl Shift E)", or only the words.
    [[nodiscard]] std::string tip(std::string_view words, std::string_view command) const;

private:
    std::map<std::string, std::string, std::less<>> m_keys;
};

} // namespace guoi::window
