// The inside of Help, shared by the files that implement it.
#pragma once

#include "lsp/fitted_card.hpp"
#include "lsp/help.hpp"
#include "lsp/passages_view.hpp"

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace guoi::lsp {

struct Help::State : std::enable_shared_from_this<Help::State> {
    editor::View& view;
    editor::Document& document;
    Servers& servers;
    const syntax::Language& language;
    std::string path;
    Hooks hooks;
    int tab_size;
    bool tabs;

    State(editor::View& v, editor::Document& d, Servers& s, const syntax::Language& l, std::string p, Hooks h); // as in Help

    // ── the card that explains (help_cards.cpp) ─────────────────────────────
    FittedCard explaining;
    Explained explained;
    int explain_turn = 0;        // an answer to an older question is not shown
    bool explain_by_hand = false; // asked for with the keyboard
    void explain(text::Position at, bool by_hand);
    void read(std::optional<Hover> hover, text::Position at);
    void answered(text::Position at, std::vector<Passage> passages);
    void show_explained(text::Position at);
    void stop_explaining();
    [[nodiscard]] std::vector<editor::Mark> problems_at(text::Position at) const;

    // ── the card with the arguments of a call (help_cards.cpp) ──────────────
    FittedCard describing;
    Arguments arguments;
    text::Position call;            // where the card is
    std::uint64_t seen_version = 0; // of the text, to notice what came without typing
    std::string closed_label;       // Escape: not again for this call
    bool arguments_wait = false;
    int arguments_turn = 0;
    [[nodiscard]] text::Position place_in_call() const;
    [[nodiscard]] char call_sign(char typed, bool changed) const;
    void look_for_arguments(char typed);
    void ask_for_arguments();
    void show_arguments(Signature signature);
    void stop_describing();

    // ── what one can do with a name (help_actions.cpp) ──────────────────────
    int action = 0; // only the newest one may still do something
    void go_to_definition(text::Position at);
    void find_uses(text::Position at);
    void rename(text::Position at);
    void rename_to(text::Position at, const std::string& name, std::uint64_t version);
    void format_now();
    // `done(changed)`, always.
    void format(int size, bool with_tabs, std::function<void(bool changed)> done);

    // Says why not when smart help cannot answer now.
    [[nodiscard]] bool can_ask() const;
    [[nodiscard]] std::string name_at(text::Position at) const;
    // The place to ask about when a key was pressed: the word at the caret.
    [[nodiscard]] text::Position asked_place() const;
    // Starts an action: later ones end it, and when it takes long it says so.
    [[nodiscard]] int begin(const std::string& what);
    [[nodiscard]] bool still(int wanted, std::uint64_t version) const { return action == wanted && document.version() == version; }
};

} // namespace guoi::lsp
