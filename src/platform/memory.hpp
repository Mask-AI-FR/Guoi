// What closed files and finished searches leave free inside of the program goes
// back to the system, where others can use it.
#pragma once

namespace guoi::platform {

// Takes up to a tenth of a second when there is much to give back, so it belongs
// into a quiet moment. Does nothing when it is little. Any thread.
void give_memory_back();

} // namespace guoi::platform
