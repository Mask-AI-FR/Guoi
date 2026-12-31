// The settings, as a tab beside the files.
#include "git/diff_view.hpp"
#include "look/widgets.hpp"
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

bamboo::Element updates_view(bamboo::Ui& ui, Updater& updater) {
    using bamboo::Element;
    using bamboo::div;
    using bamboo::px;
    const look::Tokens& t = look::tokens();
    const Updater::State state = updater.state();
    const std::string detail = updater.status_line().empty() ? "Checks GitHub Releases for newer versions." : updater.status_line();

    look::Button action;
    action.small = true;
    if (state == Updater::State::idle) {
        action.words = "Check for updates";
        action.icon = "ArrowSync";
        action.click = [&updater] { updater.check(false); };
    } else if (state == Updater::State::checking) {
        action.words = "Checking";
        action.enabled = false;
    } else if (state == Updater::State::available) {
        action.words = updater.button_words();
        action.icon = "ArrowDownload";
        action.main = true;
        action.click = [&updater] { updater.act(); };
    } else if (state == Updater::State::working) {
        action.words = "Cancel";
        action.click = [&updater] { updater.cancel(); };
    } else if (state == Updater::State::in_terminal) {
        action.words = "Installing in terminal";
        action.enabled = false;
    } else if (state == Updater::State::ready) {
        action.words = "Restart Guoi";
        action.icon = "ArrowClockwise";
        action.main = true;
        action.click = [&updater] { updater.act(); };
    }

    Element info = div().flex_col().gap(2);
    info.child(look::label("Guoi " + updater.current_version(), t.text));
    info.child(look::label(detail, t.soft, look::kSmallText).text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(1.4f));
    Element top = div().flex_row().items_center().gap(16).min_h(px(44)).child(std::move(info)).child(bamboo::spacer()).child(look::button(ui, action));
    Element toggle = div().flex_col().pt(8).child(look::check_box(ui, settings::current().check_updates, "Check GitHub for new versions automatically", [](bool on) {
        settings::change([on](settings::Settings& next) { next.check_updates = on; });
    }));
    return div().flex_col().gap(4).child(std::move(top)).child(std::move(toggle));
}

class SettingsPage final : public Page {
public:
    explicit SettingsPage(WindowState& state) : m_state(state), m_text({}, *state.workspace->parts().servers, {}), m_difference({}, {}, {}, {}) {}

    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui) override {
        Workspace& workspace = *m_state.workspace;
        const settings::Extra updates{"Updates", [this](bamboo::Ui& inside) { return updates_view(inside, m_state.updater); }};
        const settings::Extra servers{"Smart help", [&workspace](bamboo::Ui& inside) { return lsp::servers_page(inside, *workspace.parts().servers); }};
        return settings::settings_page(ui, every_command(), {updates, servers}, [&workspace] { workspace.open(settings::file_path()); });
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
