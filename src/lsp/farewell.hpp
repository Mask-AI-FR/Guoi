// Work that ends by itself a moment after nobody needs it any more, such as
// stopping a program. Nobody waits for it, except the end of the app.
#pragma once

#include "platform/process.hpp"

#include <functional>
#include <memory>

namespace guoi::lsp {

// Runs `work` on a thread of its own. It must notice soon when it should stop.
void on_its_own(std::function<void()> work);

// The program has been told to go. It gets a short time for that.
void see_off(std::unique_ptr<platform::Process> process);

// Waits until all of them are gone, but only a moment. The last thing the app
// does, so that no program stays behind.
void wait_for_farewells();

} // namespace guoi::lsp
