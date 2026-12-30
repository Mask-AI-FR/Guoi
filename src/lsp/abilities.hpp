// What Guoi tells a language server it can do, and what the server says it can.
#pragma once

#include "json/json.hpp"
#include "lsp/positions.hpp"

#include <cstdint>
#include <string>

namespace guoi::lsp {

struct Abilities {
    enum class Sync : std::uint8_t { none, whole_text, small_edits };
    Units units = Units::utf16;
    Sync sync = Sync::none;
    bool save = false;
    bool save_with_text = false;
    bool suggestions = false;
    bool more_about_suggestions = false;
    std::string suggestion_signs; // that ask for suggestions, such as '.'
    bool explains = false;
    bool arguments = false;
    std::string argument_signs; // that start or go on with the arguments of a call
    bool definition = false;
    bool uses = false;
    bool rename = false;
    bool rename_check = false; // it can say first whether a name can be changed
    bool format = false;
    bool problems_on_request = false; // it waits to be asked for them...
    std::string problems_name;        // ...by this name, when it has one
    bool problems_between_files = false; // a change in one file can be a problem in another
    bool more_folders = false; // it takes in another project while it runs
};

// The first message of a conversation. Only what is really done here is promised.
[[nodiscard]] json::Value our_abilities();
[[nodiscard]] Abilities read_abilities(const json::Value& answer);

} // namespace guoi::lsp
