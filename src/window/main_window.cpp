#include "window/main_window.hpp"

#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "settings/settings.hpp"
#include "window/commands.hpp"
#include "window/drag_strip.hpp"
#include "window/menus.hpp"
#include "window/place_text.hpp"
#include "window/side_bar.hpp"
#include "window/small_parts.hpp"
#include "window/status_parts.hpp"
#include "window/tab_row.hpp"
#include "window/title_bar.hpp"
#include "window/view_actions.hpp"
#include "window/welcome.hpp"
#include "window/window_state.hpp"

#include <bamboo/core/window_corners.hpp>
#include <bamboo/core/window_extras.hpp>

#include <cstdlib>
#include <filesystem>
#include <string_view>
#include <utility>

namespace guoi::window {

namespace {

using bamboo::Element;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr float kCorner = 12;
constexpr int kFloatingLayer = 900; // below the menus and questions of look
constexpr std::string_view kDraggedFile = "file\n";

// The code sits in one solid piece and the frame goes around it: a thin line
// above it and, beside the side bar, on its left. It does not cut what is in
// it: suggestions hang out of the code over the side bar and the terminal.
Element slab(bool beside_side_bar, Element inside) {
    Element out = div().flex_col().grow().min_w(px(0)).pt(1).bg(tokens().line);
    inside.grow().min_h(px(0)).bg(tokens().slab);
    if (beside_side_bar) {
        out.pl(1).rounded_tl(kCorner);
        inside.rounded_tl(kCorner - 1);
    }
    return out.child(std::move(inside));
}

} // namespace

struct MainWindow::State {
    WindowState now;
    TabRow tab_row;
    bamboo::GlobalKeyHandlerId keys = 0;
    bool offered = false; // texts from a run that ended badly
    std::string name;     // of the window, for the overview of the desktop

    explicit State(bamboo::Ui& ui);
    ~State() { now.ui.remove_global_key_handler(keys); }
    State(const State&) = delete;
    State& operator=(const State&) = delete;
    void open_files(const std::vector<std::string>& files);
    [[nodiscard]] Element build();

private:
    [[nodiscard]] TabRow::Hooks tab_hooks();
    [[nodiscard]] TitleBar title(const Layout& layout);
    [[nodiscard]] Element side(const Layout& layout);
    [[nodiscard]] Element side_view(SideView view);
    [[nodiscard]] Element page();
    [[nodiscard]] Element code(const Layout& layout);
    void name_window();
    void add_strips(Element& root, const Layout& layout);
};

MainWindow::State::State(bamboo::Ui& ui) : now(ui), tab_row(tab_hooks()) {
    // Before the one of the menus, which comes with the first drawing: that
    // one takes every key while a menu is open, and `key_pressed` leaves them.
    keys = ui.add_global_key_handler([this](const bamboo::GlobalKeyEvent& event) { return key_pressed(now, event); });
}

TabRow::Hooks MainWindow::State::tab_hooks() {
    return {.show = [this](int tab) { now.workspace->files().show(tab); },
            .keep = [this](int tab) { now.workspace->keep(tab); },
            .close = [this](int tab) { now.workspace->closing().close({tab}); },
            .move = [this](int tab, int place) { now.workspace->move_tab(tab, place); },
            .menu = [this](int tab, float x, float y) { open_tab_menu(now, tab, x, y); }};
}

void MainWindow::State::open_files(const std::vector<std::string>& files) {
    for (const std::string& words : files) {
        const PlaceText place = parse_place(words);
        std::error_code error;
        const auto path = std::filesystem::absolute(place.path, error).lexically_normal();
        // "guoi notes.txt" in a terminal begins the file when there is none.
        now.workspace->files().open(path.string(), {.at = place.at, .make = true});
    }
}

// ── Drawing ────────────────────────────────────────────────────────────────

TitleBar MainWindow::State::title(const Layout& layout) {
    TitleBar out;
    const Updater::State update_state = now.updater.state();
    const bool has_update = update_state != Updater::State::idle && update_state != Updater::State::checking;
    out.folder = std::filesystem::path(now.workspace->root()).filename().string();
    out.room = title_room(now.ui.width(), layout, has_update);
    out.desktop = bamboo::window_abilities(now.ui);
    out.can_run = !now.workspace->root().empty() || now.workspace->files().current_text();
    out.running = now.runner.running();
    out.find_keys = now.keys.of("go.anything");
    out.run_tip = now.keys.tip(now.runner.tip(), out.running ? "run.stop" : "run.start");
    out.choose_tip = now.keys.tip("Choose what to run", "run.choose");
    if (has_update) {
        UpdateButton button;
        button.words = now.updater.button_words();
        button.icon = update_state == Updater::State::ready ? "ArrowClockwise" : "ArrowDownload";
        button.tip = now.updater.button_tip();
        button.accent = update_state == Updater::State::available || update_state == Updater::State::ready;
        if (update_state != Updater::State::in_terminal) button.click = [this] { now.updater.act(); };
        out.update = std::move(button);
    }
    out.folder_menu = [this](float x, float y) { open_folder_menu(now, x, y); };
    out.find = [this] { now.palette.open(); };
    out.run = [this] { now.runner.running() ? now.runner.stop() : now.runner.start(); };
    out.run_menu = [this] { open_run_menu(now); };
    return out;
}

Element MainWindow::State::side_view(SideView view) {
    FolderParts& parts = now.workspace->parts();
    if (view == SideView::problems) {
        TextFile* file = now.workspace->files().current_text();
        parts.problems->show_language(file ? &file->language() : nullptr);
        return parts.problems->build(now.ui);
    }
    if (!parts.index) return look::empty_state(now.ui, "Folder", "No folder is open", {.words = "Open a folder", .click = [this] { ask_what_to_open(now); }});
    switch (view) {
    case SideView::files: return parts.files->build(now.ui);
    case SideView::search: return parts.search->build(now.ui);
    default: return parts.changes->build(now.ui);
    }
}

Element MainWindow::State::side(const Layout& layout) {
    FolderParts& parts = now.workspace->parts();
    SideBar bar{.view = layout.view, .width = layout.side_width, .keys = now.keys};
    bar.changes = parts.repositories ? parts.repositories->changed_files() : 0;
    bar.problems = parts.problems->count();
    bar.choose = [this](SideView view) { show_side(now, view); };
    bar.build = [this, view = layout.view] { return side_view(view); };
    return side_bar(now.ui, bar);
}

Element MainWindow::State::page() {
    if (Page* shown = now.workspace->files().current_page()) return shown->build(now.ui);
    if (!now.workspace->root().empty()) return no_file_page(now.keys);
    return welcome_page(now.ui, {.folders = settings::remembered().folders,
                                 .keys = now.keys,
                                 .open = [this] { ask_what_to_open(now); },
                                 .new_file = [this] { now.workspace->files().open_new(); },
                                 .open_folder = [this](const std::string& folder) { open_path(now, folder); }});
}

Element MainWindow::State::code(const Layout& layout) {
    Element out = div().flex_col();
    Tabs& tabs = now.workspace->files().tabs();
    if (!tabs.all().empty()) out.child(tab_row.build(now.ui, tabs));
    Element middle = div().flex_col().grow().min_h(px(0)).child(page());
    // A row of the tree carries its path.
    middle.drop_target(std::string(kDraggedFile) + "*", [this](const bamboo::DropEvent& drop) { open_dragged(now, drop.item.substr(kDraggedFile.size())); });
    out.child(std::move(middle));
    if (layout.terminal) {
        Element panel = div().flex_col().h(px(layout.terminal_height)).shrink(0);
        out.child(panel.child(now.workspace->parts().terminals->build(now.ui)));
    }
    return out;
}

void MainWindow::State::name_window() {
    const std::string folder = std::filesystem::path(now.workspace->root()).filename().string();
    std::string words;
    if (const Tab* tab = now.workspace->files().tabs().current()) {
        words = (tab->path.empty() ? tab->title : std::filesystem::path(tab->path).filename().string()) + " - ";
    }
    if (!folder.empty()) words += folder + " - ";
    words += "Guoi";
    if (words != name) bamboo::set_window_title(now.ui, name = words);
}

void MainWindow::State::add_strips(Element& root, const Layout& layout) {
    const float below = look::kStatusBar;
    Layout& wanted = now.workspace->layout();
    if (layout.side) {
        Element strip = drag_strip(now.ui, {.key = "side-strip",
                                            .drag = [&wanted](float at) { wanted.side_width = at; platform::repaint(); },
                                            .usual = [&wanted] { wanted.side_width = kSideWidth; platform::repaint(); }});
        strip.left(layout.side_width - kDragStrip / 2).top(look::kTitleBar).h(px(now.ui.height() - look::kTitleBar - below));
        root.child(std::move(strip));
    }
    if (layout.terminal) {
        Element strip = drag_strip(now.ui, {.key = "terminal-strip",
                                            .upright = false,
                                            .drag = [this, &wanted, below](float at) { wanted.terminal_height = now.ui.height() - below - at; platform::repaint(); },
                                            .usual = [&wanted] { wanted.terminal_height = kTerminalHeight; platform::repaint(); }});
        const float left = layout.side ? layout.side_width + kDragStrip : 0;
        strip.left(left).top(now.ui.height() - below - layout.terminal_height - kDragStrip / 2).w(px(now.ui.width() - left));
        root.child(std::move(strip));
    }
}

Element MainWindow::State::build() {
    if (!std::exchange(offered, true)) offer_unsaved_texts(now);
    now.keys = ShownKeys(commands_now(now));
    name_window();
    const Layout layout = fitted(now.workspace->layout(), now.ui.width(), now.ui.height());
    // A click on an empty spot of the frame leaves the keyboard in the code.
    Element root = div().flex_col().size_full().bg(tokens().frame).press_keeps_focus();
    const bool big = fills_the_screen(now.ui);
    if (!big) root.border(1, tokens().edge).rounded(kCorner);
    bamboo::cut_window_corners(now.ui, big ? 0 : kCorner);
    const TitleBar bar = title(layout);
    root.child(title_bar(now.ui, bar));
    Element middle = div().flex_row().grow().min_h(px(0));
    if (layout.side) middle.child(side(layout));
    middle.child(slab(layout.side, code(layout)));
    root.child(std::move(middle));
    root.child(div().h(px(1)).shrink(0).bg(tokens().line));
    root.child(status_bar(now.ui, status_now(now)));
    add_strips(root, layout);
    // Only one of them can have the keyboard, and the dialog waits for an answer.
    if (now.place_dialog.is_open()) now.palette.close();
    if (now.palette.is_open()) root.child(now.palette.build(now.ui, bar.room.name).index(kFloatingLayer));
    if (now.place_dialog.is_open()) root.child(now.place_dialog.build(now.ui).index(kFloatingLayer));
    root.child(look::overlays(now.ui));
    return root;
}

// ── The outside ────────────────────────────────────────────────────────────

MainWindow::MainWindow(bamboo::Ui& ui) : m_state(std::make_unique<State>(ui)) { start_with(m_state->now, {}, {}); }
MainWindow::~MainWindow() = default;

void MainWindow::begin(const Beginning& beginning) {
    if (!beginning.folder.empty()) start_with(m_state->now, beginning.folder, beginning.session);
    m_state->open_files(beginning.files);
}

Element MainWindow::build() { return m_state->build(); }

bool MainWindow::may_close() { return window::may_close(m_state->now); }

void MainWindow::dropped(const std::vector<std::string>& paths) {
    for (const std::string& path : paths) open_path(m_state->now, path);
}

void MainWindow::focus_changed(bool focused) {
    Workspace& workspace = *m_state->now.workspace;
    if (!focused) return workspace.window_went_away();
    settings::check_again();
    workspace.window_came_back();
}

void MainWindow::check_for_updates_on_start() {
    if (!settings::current().check_updates || std::getenv("GUOI_NO_UPDATE_CHECK")) return;
    platform::after(3.0f, m_state->now.lifetime.guard([this] {
        if (settings::current().check_updates) m_state->now.updater.check(true);
    }));
}

Updater& MainWindow::updater() { return m_state->now.updater; }

std::vector<std::string> MainWindow::tab_names() const {
    std::vector<std::string> out;
    for (const TabName& name : m_state->now.workspace->files().tabs().names()) out.push_back(name.name);
    return out;
}

std::vector<TextFile*> MainWindow::texts() const { return m_state->now.workspace->files().texts(); }

std::string MainWindow::shown_name() const {
    Tabs& tabs = m_state->now.workspace->files().tabs();
    const std::vector<std::string> names = tab_names();
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (&tabs.all()[i] == tabs.current()) return names[i];
    }
    return {};
}

} // namespace guoi::window
