// The settings, as a tab beside the files.
#include "git/diff_view.hpp"
#include "lsp/servers_view.hpp"
#include "settings/settings.hpp"
#include "settings/settings_view.hpp"
#include "window/commands.hpp"
#include "window/page.hpp"
#include "window/text_file.hpp"
#include "window/window_state.hpp"

#include <algorithm>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

namespace guoi::window {

namespace {

class SettingsPage final : public Page {
public:
    explicit SettingsPage(WindowState& state) : m_state(state), m_text({}, *state.workspace->parts().servers, {}), m_difference({}, {}, {}, {}) {}

    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui) override {
        Workspace& workspace = *m_state.workspace;
        const settings::Extra servers{"Smart help", [&workspace](bamboo::Ui& inside) { return lsp::servers_page(inside, *workspace.parts().servers); }};
        return settings::settings_page(ui, every_command(), {servers}, [&workspace] { workspace.open(settings::file_path()); });
    }
    void focus() override { settings::focus_settings_page(m_state.ui); }

private:
    [[nodiscard]] std::vector<keys::Command> every_command() {
        std::vector<keys::Command> out = commands_with_usual_keys(m_state, &m_text);
        std::ranges::move(m_difference.commands(), std::back_inserter(out));
        return out;
    }

    WindowState& m_state;
    // Nobody sees these two. The list of shortcuts shows every command there
    // is, and only a text and a difference know what can be done with them.
    TextFile m_text;
    git::DiffView m_difference;
};

} // namespace

void open_settings(WindowState& state) {
    OpenFiles& files = state.workspace->files();
    if (const Tab* open = files.tabs().find(TabKind::settings, {})) return files.show(open->id);
    Tab tab;
    tab.kind = TabKind::settings;
    tab.title = "Settings";
    tab.page = std::make_shared<SettingsPage>(state);
    files.put(std::move(tab));
}

} // namespace guoi::window
