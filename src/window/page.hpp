// What a tab shows: a text, a picture, the settings, the changes of a file.
#pragma once

#include "keys/keys.hpp"

#include <bamboo/core/app.hpp>

#include <string>
#include <vector>

namespace guoi::window {

class TextFile;

class Page {
public:
    virtual ~Page() = default;
    [[nodiscard]] virtual bamboo::Element build(bamboo::Ui& ui) = 0;
    virtual void focus() {} // takes the keyboard
    // The open text, for those pages that are one.
    [[nodiscard]] virtual TextFile* text_file() { return nullptr; }
    // Bigger or smaller, 0: as usual. False when the page leaves that to the
    // settings, as texts do: then all of them change.
    virtual bool zoom(int) { return false; }
    virtual void apply_settings() {}
    // What can be done with it, for the list of commands while it is on screen.
    [[nodiscard]] virtual std::vector<keys::Command> commands() { return {}; }
    // Somebody wrote to these files; an empty list means any file.
    virtual void changed_on_disk(const std::vector<std::string>&) {}
};

} // namespace guoi::window
