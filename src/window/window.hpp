// The window: everything the other parts offer, put together.
#pragma once

#include <string>
#include <vector>

namespace guoi::window {

struct Start {
    std::string folder;             // empty = the last one
    std::vector<std::string> files; // "main.go", "main.go:12", "main.go:12:4"
    bool empty = false;             // the welcome page, whatever was open before
};

// Opens the window and returns when it closes.
int run(const Start& start);

} // namespace guoi::window
