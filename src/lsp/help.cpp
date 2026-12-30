#include "lsp/help.hpp"

#include "lsp/help_state.hpp"

namespace guoi::lsp {

Help::State::State(editor::View& v, editor::Document& d, Servers& s, const syntax::Language& l, std::string p, Hooks h)
    : view(v), document(d), servers(s), language(l), path(std::move(p)), hooks(std::move(h)), tab_size(l.indent), tabs(l.tabs), explaining(v, "explanation"),
      describing(v, "arguments") {}

Help::Help(editor::View& view, editor::Document& document, Servers& servers, const syntax::Language& language, std::string path, Hooks hooks)
    : m_state(std::make_shared<State>(view, document, servers, language, std::move(path), std::move(hooks))) {}

Help::~Help() {
    // Answers may still be on their way and hold the state for a moment.
    m_state->stop_explaining();
    m_state->stop_describing();
    ++m_state->action;
}

void Help::set_path(std::string path) { m_state->path = std::move(path); }

void Help::set_indent(int tab_size, bool tabs) {
    m_state->tab_size = tab_size;
    m_state->tabs = tabs;
}

bool Help::before_key(int key, int mods) {
    if (key != keys::kEscape || mods != 0) return false;
    if (m_state->explaining.shown()) return (m_state->stop_explaining(), true);
    if (!m_state->describing.shown()) return false;
    m_state->closed_label = m_state->arguments.signature.label;
    m_state->stop_describing();
    return true;
}

void Help::on_typed(std::string_view typed) {
    m_state->stop_explaining();
    if (!typed.empty()) m_state->look_for_arguments(typed.back());
}

void Help::on_moved() {
    m_state->stop_explaining();
    m_state->look_for_arguments(0);
}

void Help::on_rest(text::Position at) {
    // Somebody is choosing a suggestion: a second card would be in the way.
    if (!m_state->view.card_shown("suggestions")) m_state->explain(at, false);
}

void Help::on_leave() {
    if (!m_state->explain_by_hand) m_state->stop_explaining();
}

void Help::on_follow(text::Position at) { m_state->go_to_definition(at); }

void Help::close() {
    m_state->stop_explaining();
    m_state->stop_describing();
}

void Help::format(int tab_size, bool tabs, std::function<void()> done) {
    m_state->format(tab_size, tabs, [done = std::move(done)](bool) { done(); });
}

std::vector<keys::Command> Help::commands() {
    const auto command = [this](std::string id, std::string title, std::string_view chord, void (*run)(State&)) {
        keys::Command out;
        out.id = std::move(id);
        out.title = std::move(title);
        out.chords = keys::chords({chord});
        out.focus = keys::Focus::code;
        out.run = [weak = std::weak_ptr(m_state), run] {
            if (const auto state = weak.lock()) run(*state);
        };
        return out;
    };
    return {command("help.definition", "Go to definition", "F12", [](State& state) { state.go_to_definition(state.asked_place()); }),
            command("help.uses", "Find uses", "Shift+F12", [](State& state) { state.find_uses(state.asked_place()); }),
            command("help.rename", "Rename everywhere", "F2", [](State& state) { state.rename(state.asked_place()); }),
            command("help.format", "Format this file", "Shift+Alt+F", [](State& state) { state.format_now(); }),
            command("help.explain", "Explain this", "Ctrl+I", [](State& state) { state.explain(state.asked_place(), true); })};
}

} // namespace guoi::lsp
