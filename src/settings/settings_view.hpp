// The settings page, shown in a tab like a file.
#pragma once

#include "keys/keys.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <string>
#include <vector>

namespace guoi::settings {

// A page another part adds, such as the language servers.
struct Extra {
    std::string title;
    std::function<bamboo::Element(bamboo::Ui&)> build;
};

// `commands` fills the list of shortcuts: give them with the keys they came
// with, the page knows the user's own. `open_file` opens settings.json for
// those who like to type.
[[nodiscard]] bamboo::Element settings_page(bamboo::Ui& ui, const std::vector<keys::Command>& commands,
                                            const std::vector<Extra>& extras, const std::function<void()>& open_file);

} // namespace guoi::settings
