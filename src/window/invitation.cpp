#include "window/invitation.hpp"

#include "look/widgets.hpp"
#include "lsp/offers.hpp"
#include "lsp/servers.hpp"
#include "settings/settings.hpp"
#include "window/text_file.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace guoi::window {

namespace {

// True when one click is all it takes. Something that is missing on this
// computer would only make a longer story, and the status bar tells it.
bool can_come(const lsp::Info& info) { return info.state == lsp::State::missing && !info.install.empty() && info.needs.empty() && !lsp::was_refused(info); }

} // namespace

void Invitation::typed(lsp::Servers& servers, const TextFile& file) {
    if (m_said || !file.unsaved()) return;
    const syntax::Language& language = file.language();
    const lsp::Info info = servers.info(language);
    std::vector<std::string>& invited = settings::remembered().invited;
    if (!can_come(info) || std::ranges::count(invited, info.id) > 0) return;
    m_said = true;
    invited.push_back(info.id);
    settings::save_remembered();
    look::say_with_action("Guoi can find errors in " + language.name + " and suggest names while you write.", false, "Get smart help",
                          servers.later([&language](lsp::Servers& there) { lsp::offer(there, language); }));
}

} // namespace guoi::window
