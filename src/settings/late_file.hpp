// A small file that the window changes often. Writing waits for the disk, so it
// happens in the background, one after the other, and always with the newest text.
#pragma once

#include "platform/files.hpp"

#include <functional>
#include <memory>
#include <string>

namespace guoi::settings {

class LateFile {
public:
    // `failed` hears on the window thread why the file could not be written.
    LateFile(platform::fs::path path, std::function<void(const std::string& reason)> failed);

    // What the file says, or is about to say. A failure means there is no file
    // or it cannot be read.
    [[nodiscard]] platform::Result<std::string> text() const;
    void write(std::string text);
    // Changes when somebody else has written the file. Our own writing does not count.
    [[nodiscard]] bool changed_outside();
    // Waits until everything is on the disk. For the end of the app.
    void finish();
    [[nodiscard]] const platform::fs::path& path() const;

private:
    struct State;
    static void write_newest(const std::shared_ptr<State>& state);
    std::shared_ptr<State> m_state;
};

} // namespace guoi::settings
