// Languages inside other languages: a script in a page, code in a README.
#pragma once

#include "syntax/grammar.hpp"
#include "syntax/language.hpp"
#include "syntax/lines.hpp"
#include "syntax/painter.hpp"
#include "syntax/tree.hpp"

#include <map>
#include <memory>
#include <set>
#include <vector>

namespace guoi::syntax {

// A part of a file in another language. With neither of the two it is a part
// whose language nobody here knows.
struct Region {
    std::shared_ptr<const Grammar> grammar;
    const Language* simple = nullptr; // a language without a parser
    std::vector<TSRange> ranges;
    bool is_whole = false; // made of pieces from all over the file, read as one

    [[nodiscard]] std::uint32_t start() const { return ranges.front().start_byte; }
    [[nodiscard]] std::uint32_t end() const { return ranges.back().end_byte; }
    [[nodiscard]] std::size_t size() const;
    [[nodiscard]] Lines lines() const;
};

// A text as one of its languages sees it.
struct Layer {
    const Grammar& grammar;
    const TSTree* tree;
    const text::Text& text;
    // The parts of the text in this language. Null: all of it.
    const std::vector<TSRange>* ranges = nullptr;
};

class Embedded {
public:
    void forget();
    void follow(const TSInputEdit& edit);

    // After the file was read again: adds the lines that look different because
    // of what is embedded there.
    void update(const Layer& file, LineSet& changed);
    void paint(Painter& painter, const Layer& file);
    // What is read as one text around the code of the file. Good until the next
    // update.
    [[nodiscard]] std::vector<Layer> pages(const text::Text& text) const;

    // Reads the part of the text at a node of a layer. Null when nothing known
    // is embedded there.
    struct Reading {
        std::shared_ptr<const Grammar> grammar;
        Tree tree;
    };
    [[nodiscard]] Reading read_at(const Layer& layer, TSNode node);

private:
    // Big parts keep their tree, so that typing in one does not read it all
    // again. Small ones are read each time: that is quicker than looking after them.
    struct Kept {
        Region region;
        Tree tree;
        bool touched = false;
    };
    [[nodiscard]] Kept* kept(const Region& region);
    [[nodiscard]] Tree read(const Region& region, const text::Text& text, const TSTree* old);
    void update_parts(const Layer& layer, const LineSet& changed, LineSet& more);
    void update_one(const Region& region, const text::Text& text, LineSet& changed);
    void paint_parts(Painter& painter, const Layer& layer, int depth);

    std::vector<Kept> m_kept;
    std::map<const Grammar*, Parser> m_parsers;
    std::set<const Grammar*> m_given_up; // took too long in this file
};

} // namespace guoi::syntax
