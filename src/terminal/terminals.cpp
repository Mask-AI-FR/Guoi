#include "terminal/terminals.hpp"

#include "platform/tasks.hpp"
#include "terminal/tabs.hpp"
#include "terminal/view.hpp"

#include <utility>

namespace guoi::terminal {

Terminals::Terminals(std::string folder, Hooks hooks) : m_state(std::make_shared<State>(std::move(folder), std::move(hooks))) {
    const auto hook = [state = m_state.get()](auto task) { return state->callback(task); };
    m_state->row = std::make_shared<TabRow>(TabRow::Hooks{
        .show = hook([](State& own, int id) {
            own.choose(id);
            own.take_keyboard();
        }),
        .close = hook([](State& own, int id) { own.close({id}); }),
        .close_others = hook([](State& own, int id) { own.close_others(id); }),
        .rename = hook([](State& own, int id, const std::string& name) { own.rename(id, name); }),
        .begin_rename = hook([](State& own, int id) { own.begin_rename(id); }),
        .add = hook([](State& own) {
            own.open({});
            own.take_keyboard();
        }),
        .hide = hook([](State& own) {
            if (own.hooks.hide) own.hooks.hide();
        }),
    });
}

Terminals::~Terminals() { m_state->end_everything(); }

bamboo::Element Terminals::build(bamboo::Ui& ui) {
    State& own = *m_state;
    own.ui = &ui;
    own.begin_picture();
    if (own.tabs.empty()) own.open({});
    Pane& pane = *own.tab(own.chosen)->pane;
    if (pane.session) pane.session->set_watched(true);
    if (std::exchange(own.wants_focus, false)) pane.wants_focus = true;
    bamboo::Element out = bamboo::div().flex_col().grow(1).shrink(1).full_width().min_h(bamboo::px(0)).bg(look::tokens().slab);
    out.child(own.row->build(ui, own.views(), own.chosen));
    out.child(build_view(pane, ui, own.font_size));
    if (pane.area.w > 0) own.area = pane.area;
    return out;
}

void Terminals::set_font_size(float size) {
    if (std::exchange(m_state->font_size, size) != size) platform::repaint();
}

void Terminals::focus() { m_state->take_keyboard(); }

bool Terminals::focused() const { return m_state->has_keyboard(); }

bool Terminals::filled() const {
    const auto found = std::ranges::find(m_state->tabs, m_state->chosen, &Tab::id);
    return found != m_state->tabs.end() && found->pane->session && Session::Turn(*found->pane->session)->full_screen();
}

void Terminals::add(const std::string& folder) {
    m_state->open(folder);
    m_state->take_keyboard();
}

void Terminals::run(const std::string& title, const std::string& command) { m_state->run(title, command); }
void Terminals::stop(const std::string& title) { m_state->stop(title); }

bool Terminals::running(const std::string& title) const {
    const Tab* found = m_state->run_named(title);
    return found && found->works();
}

std::vector<std::string> Terminals::busy() const {
    std::vector<std::string> out;
    const std::vector<std::string> names = m_state->names();
    for (std::size_t i = 0; i < names.size(); ++i) {
        if (m_state->tabs[i].works()) out.push_back(names[i]);
    }
    return out;
}

std::vector<keys::Command> Terminals::commands() const {
    const auto several = m_state->callback([](State& own) { return own.tabs.size() > 1; });
    const auto one = m_state->callback([](State& own) { return !own.tabs.empty(); });
    const auto step = [this](int by) { return m_state->callback([by](State& own) { own.step(by); }); };
    constexpr keys::Focus there = keys::Focus::terminal;
    return {{"terminal.next", "Next terminal", keys::chords({"Ctrl+Shift+PageDown"}), step(1), several, there},
            {"terminal.previous", "Previous terminal", keys::chords({"Ctrl+Shift+PageUp"}), step(-1), several, there},
            {"terminal.close", "Close this terminal", keys::chords({"Ctrl+Shift+W"}), m_state->callback([](State& own) { own.close({own.chosen}); }), one, there},
            {"terminal.rename", "Rename this terminal", {}, m_state->callback([](State& own) { own.begin_rename(own.chosen); }), one, there}};
}

} // namespace guoi::terminal
