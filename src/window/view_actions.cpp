#include "window/view_actions.hpp"

#include "look/themes.hpp"
#include "look/tokens.hpp"
#include "platform/tasks.hpp"
#include "settings/settings.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace guoi::window {

namespace {

constexpr float kSmallestText = 8;
constexpr float kBiggestText = 32;
constexpr std::size_t kLongestSearch = 200;

std::string selected_words(WindowState& state) {
    TextFile* file = state.workspace->files().current_text();
    std::string words = file ? file->view().selected_text() : std::string();
    if (words.size() > kLongestSearch || words.find('\n') != std::string::npos) words.clear();
    return words;
}

} // namespace

void focus_page(WindowState& state) {
    if (Page* page = state.workspace->files().current_page()) page->focus();
}

void step_tab(WindowState& state, int by) {
    OpenFiles& files = state.workspace->files();
    files.tabs().step(by);
    files.show(files.tabs().current()->id);
}

void close_other_tabs(WindowState& state, int tab) {
    std::vector<int> others;
    for (const Tab& one : state.workspace->files().tabs().all()) {
        if (one.id != tab) others.push_back(one.id);
    }
    state.workspace->closing().close(others);
}

void toggle_side(WindowState& state) {
    Layout& layout = state.workspace->layout();
    layout.side = !layout.side;
    if (!layout.side) focus_page(state); // the keyboard may have been in there
    // Somebody who types goes on typing. With no file open there is nothing but the tree.
    else if (state.workspace->files().tabs().all().empty() && layout.view == SideView::files) state.workspace->parts().files->focus();
    platform::repaint();
}

void show_side(WindowState& state, SideView view) {
    if (!state.workspace->root().empty() && view == SideView::search) return search_everywhere(state);
    if (!state.workspace->root().empty() && view == SideView::changes) return show_changes(state);
    state.workspace->show_side(view);
    if (!state.workspace->root().empty() && view == SideView::files) state.workspace->parts().files->focus();
}

void toggle_terminal(WindowState& state) {
    const bool shown = state.workspace->layout().terminal;
    if (shown && !state.workspace->parts().terminals->focused()) return state.workspace->parts().terminals->focus();
    state.workspace->show_terminal(!shown);
}

void new_terminal(WindowState& state) {
    state.workspace->parts().terminals->add();
    state.workspace->show_terminal(true);
}

void search_everywhere(WindowState& state) {
    const std::string words = selected_words(state);
    state.workspace->show_side(SideView::search);
    state.workspace->parts().search->start(words);
}

void replace_everywhere(WindowState& state) {
    const std::string words = selected_words(state);
    state.workspace->show_side(SideView::search);
    state.workspace->parts().search->start_replacing(words);
}

void show_changes(WindowState& state) {
    state.workspace->show_side(SideView::changes);
    state.workspace->parts().changes->focus_message();
}

void zoom(WindowState& state, int steps) {
    Page* page = state.workspace->files().current_page();
    if (page && page->zoom(steps)) return;
    settings::change([steps](settings::Settings& settings) {
        const float size = steps == 0 ? settings::Settings{}.code_size : settings.code_size + static_cast<float>(steps);
        settings.code_size = std::clamp(size, kSmallestText, kBiggestText);
    });
}

void switch_colours() {
    settings::change([](settings::Settings& settings) {
        settings.theme = look::shade() == look::Shade::dark ? settings::Theme::light : settings::Theme::dark;
    });
}

void choose_theme(WindowState& state) {
    const std::string& active = settings::theme_id();
    std::vector<PaletteRow> rows;
    int start = 0;
    for (const look::Theme& theme : look::themes()) {
        if (theme.id == active) start = static_cast<int>(rows.size());
        PaletteRow row;
        row.words = std::string(theme.name);
        row.icon = theme.shade == look::Shade::dark ? "Moon" : "Brightness";
        row.place = theme.shade == look::Shade::dark ? "Dark" : "Light";
        if (theme.id == active) row.note = "now";
        row.look = [id = theme.id] {
            look::choose(id);
            platform::repaint();
        };
        row.run = [id = theme.id, shade = theme.shade] {
            settings::change([id, shade](settings::Settings& next) {
                if (shade == look::Shade::dark) next.dark_theme = std::string(id);
                else next.light_theme = std::string(id);
                if (next.theme != settings::Theme::system || settings::shade() != shade) {
                    next.theme = shade == look::Shade::dark ? settings::Theme::dark : settings::Theme::light;
                }
            });
            use_chosen_colours();
        };
        rows.push_back(std::move(row));
    }
    state.palette.choose("Change the theme", std::move(rows), start, [] {
        use_chosen_colours();
        platform::repaint();
    });
}

void use_chosen_colours() { look::choose(settings::theme_id()); }

void follow_settings(WindowState& state) {
    const auto follow = state.lifetime.guard([&state](const settings::Settings&) {
        use_chosen_colours();
        if (state.workspace) state.workspace->apply_settings();
        platform::repaint();
    });
    settings::listen(follow);
}

} // namespace guoi::window
