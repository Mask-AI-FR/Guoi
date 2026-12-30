#include "settings/desktop_shade.hpp"

#include "platform/process.hpp"
#include "platform/tasks.hpp"

namespace guoi::settings {

namespace {

// "ReadOne" is the newer name of the same question; old desktops know "Read".
std::optional<look::Shade> ask_with(const char* question) {
    const platform::Finished done = platform::run({.words = {"busctl", "--user", "--timeout=2", "call", "org.freedesktop.portal.Desktop",
                                                              "/org/freedesktop/portal/desktop", "org.freedesktop.portal.Settings", question,
                                                              "ss", "org.freedesktop.appearance", "color-scheme"}},
                                                  3);
    return done.code == 0 ? shade_in(done.output) : std::nullopt;
}

} // namespace

std::optional<look::Shade> shade_in(std::string_view printed) {
    const std::size_t end = printed.find_last_not_of(" \n");
    if (end == std::string_view::npos || (end > 0 && printed[end - 1] != ' ')) return std::nullopt;
    switch (printed[end]) {
    case '1': return look::Shade::dark;
    // 0 is "no wish", which every desktop shows in light.
    case '0': case '2': return look::Shade::light;
    default: return std::nullopt;
    }
}

void ask_desktop(std::function<void(std::optional<look::Shade>)> answer) {
    platform::in_background(
        [] {
            const std::optional<look::Shade> first = ask_with("ReadOne");
            return first ? first : ask_with("Read");
        },
        std::move(answer));
}

} // namespace guoi::settings
