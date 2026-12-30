// Reads one file with its parser, on a helper thread. It keeps what it knows
// between edits, so reading again only costs what changed.
#pragma once

#include "syntax/embedded.hpp"
#include "syntax/grammar.hpp"
#include "syntax/language.hpp"
#include "syntax/lines.hpp"
#include "syntax/painter.hpp"
#include "syntax/slots.hpp"
#include "syntax/tree.hpp"

#include <memory>
#include <optional>
#include <vector>

namespace guoi::syntax {

// The parts of a file, for folding and for the bar beside the line numbers.
struct Outline {
    std::vector<Fold> folds;
    std::vector<Symbol> symbols;
};

class Reader {
public:
    explicit Reader(const Language& language) : m_language(language) {}
    [[nodiscard]] const Language& language() const { return m_language; }

    // A whole new text will come: nothing of the old one helps.
    void forget();
    // Edits since the last read().
    void follow(const std::vector<text::Change>& changes);

    // False when `pause` stopped it: the same call goes on from there. Nothing
    // to do when no edit came since the last time.
    [[nodiscard]] bool read(const text::Text& text, const Pause& pause = {});
    // Reading takes too long. Only simple colours for the next edits, until the
    // parser gets another chance.
    void give_up();

    // The lines that may look different since the last call.
    [[nodiscard]] LineSet take_changed();
    [[nodiscard]] Rows paint(Lines lines);
    // Goes through the whole file. Nothing comes back when `stop` ended it.
    [[nodiscard]] std::optional<Outline> outline(const Pause& stop = {});
    // A copy for another thread. Null without a parser.
    [[nodiscard]] Tree tree() const;

private:
    struct Finds;
    [[nodiscard]] std::optional<Outline> outline_by_words(const Shape& shape, const Pause& stop) const;
    // Both are false when `stop` ended them.
    [[nodiscard]] bool look_at(const Grammar& grammar, const TSTree* tree, Finds& finds) const;
    [[nodiscard]] bool look_through(const Layer& layer, Finds& finds);

    void load(); // the parser, with the first file
    void find_slots(std::size_t size_before);
    void compare_slots(const std::vector<Slot>& before, std::size_t size_before);
    [[nodiscard]] Layer file() const;
    void compare(const TSTree* old);
    [[nodiscard]] Rows guess(Lines lines) const;
    void paint_run(Lines run, Rows& out);
    void fill_holes(Painter& painter, Lines run) const;

    const Language& m_language;
    bool m_loaded = false;
    std::shared_ptr<const Grammar> m_grammar;
    Parser m_parser;
    Tree m_tree;
    bool m_stopped = false; // in the middle of a file
    bool m_is_read = false; // to the end, and nothing changed since then
    int m_last_wait = 0;    // how many edits the parser had to wait, the last time it was too slow
    int m_wait = 0;         // how many are left now
    Embedded m_embedded;
    text::Text m_text;
    std::vector<Slot> m_slots;
    std::vector<TSRange> m_between; // what the parser gets to see, when there are slots
    LineSet m_changed;
};

} // namespace guoi::syntax
