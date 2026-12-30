#include "terminal/link_actions.hpp"

#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "platform/process.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace guoi::terminal {

namespace {

std::optional<PlacedLink> link_under(const Pane& pane, float x, float y) {
    if (!pane.session) return std::nullopt;
    const Session::Turn screen(*pane.session);
    const int cell = static_cast<int>(std::floor((x - kSpaceLeft) / pane.sizes.cell));
    const auto row = static_cast<std::int64_t>(std::floor((y - kSpaceAbove) / pane.sizes.row));
    if (cell < 0 || row < 0) return std::nullopt;
    auto out = link_at(*screen, {pane.first_shown(*screen) + row, cell});
    if (out && out->link.address.empty() && !pane.hooks.open) return std::nullopt;
    return out;
}

constexpr float kAsksForCtrl = 0.1f;

// Nobody says when Ctrl is let go, so it is asked for while a link is shown.
void watch_ctrl(Pane& pane) {
    platform::after(kAsksForCtrl, pane.callback([turn = pane.link.turn](Pane& own) {
        if (own.link.turn != turn) return;
        if ((own.held_keys() & keys::kCtrl) == 0) drop_link(own);
        else watch_ctrl(own);
    }));
}

// Names of files begin where the shell is now, or where it started.
std::vector<std::string> folders_of(const Pane& pane) { return {pane.session->folder(), pane.folder}; }

} // namespace

void with_link_at(Pane& pane, float x, float y, std::function<void(const LinkState&)> then) {
    LinkState out;
    out.found = link_under(pane, x, y);
    if (!out.found || !out.found->link.address.empty()) return then(out);
    platform::in_background([written = out.found->link.file, folders = folders_of(pane)] { return find_file(written, folders); },
                            [out, then = std::move(then)](std::string path) mutable {
                                out.path = std::move(path);
                                then(out);
                            });
}

void open_link(Pane& pane, const LinkState& link) {
    if (!link.works()) return;
    const Link& to = link.found->link;
    if (to.address.empty()) {
        if (pane.hooks.open) pane.hooks.open(link.path, to.line, to.column);
        return;
    }
    platform::in_background([address = to.address] { return platform::run({{"xdg-open", address}, "/", {}, {}, {}}, 10); },
                            [](const platform::Finished& opened) {
                                if (!opened.started || opened.code != 0) look::say("The browser could not be opened.", true);
                            });
}

void follow_link(Pane& pane, float x, float y) {
    if ((pane.held_keys() & keys::kCtrl) == 0) return drop_link(pane);
    auto found = link_under(pane, x, y);
    if (!found) return drop_link(pane);
    if (pane.link.found == found) return;
    pane.link = {std::move(found), {}, pane.link.turn + 1};
    platform::repaint();
    watch_ctrl(pane);
    with_link_at(pane, x, y, pane.callback([turn = pane.link.turn](Pane& own, const LinkState& known) {
        if (own.link.turn != turn) return; // the pointer went on
        own.link.path = known.path;
        platform::repaint();
    }));
}

void drop_link(Pane& pane) {
    if (!pane.link.found) return;
    pane.link = {std::nullopt, {}, pane.link.turn + 1};
    platform::repaint();
}

} // namespace guoi::terminal
