#include "editor/folding.hpp"

#include <algorithm>
#include <optional>

namespace guoi::editor {

using syntax::Fold;

namespace {

template <class Folds>
auto place_of(Folds& folded, int first_line) {
    return std::lower_bound(folded.begin(), folded.end(), first_line, [](const Fold& fold, int line) { return fold.first_line < line; });
}

// Nothing when the change reaches over the start of the folded part: what was
// folded is not there any more, so it opens.
std::optional<Fold> followed(const Fold& fold, const text::Change& change) {
    const int added = change.new_end.line - change.old_end.line;
    if (change.start.line > fold.last_line) return fold;
    if (change.old_end.line < fold.first_line) return Fold{fold.first_line + added, fold.last_line + added};
    const bool before_first_word = change.start.column == 0 && change.start.line <= fold.first_line && change.old_end == text::Position{fold.first_line, 0};
    if (before_first_word) return Fold{fold.first_line + added, fold.last_line + added};
    if (change.start.line == fold.first_line && change.old_end.line == fold.first_line) {
        return added == 0 ? std::optional(fold) : std::nullopt;
    }
    if (change.start.line <= fold.first_line || change.old_end.line > fold.last_line) return std::nullopt;
    return Fold{fold.first_line, fold.last_line + added};
}

} // namespace

void Folding::fold(Fold part) {
    if (part.last_line <= part.first_line) return;
    const auto place = place_of(m_folded, part.first_line);
    if (place != m_folded.end() && place->first_line == part.first_line) *place = part;
    else m_folded.insert(place, part);
}

void Folding::unfold(int first_line) {
    std::erase_if(m_folded, [first_line](const Fold& fold) { return fold.first_line == first_line; });
}

const Fold* Folding::at(int first_line) const {
    const auto place = place_of(m_folded, first_line);
    return place == m_folded.end() || place->first_line != first_line ? nullptr : &*place;
}

bool Folding::hides(int line) const {
    return std::any_of(m_folded.begin(), m_folded.end(), [line](const Fold& fold) { return fold.first_line < line && line <= fold.last_line; });
}

bool Folding::reveal(int line) {
    return std::erase_if(m_folded, [line](const Fold& fold) { return fold.first_line < line && line <= fold.last_line; }) > 0;
}

void Folding::follow(const std::vector<text::Change>& changes) {
    for (const text::Change& change : changes) {
        if (m_folded.empty()) return;
        std::vector<Fold> next;
        next.reserve(m_folded.size());
        for (const Fold& fold : m_folded) {
            if (const auto kept = followed(fold, change); kept && kept->last_line > kept->first_line) next.push_back(*kept);
        }
        m_folded = std::move(next);
    }
}

void Folding::refresh(const std::vector<Fold>& known) {
    for (Fold& fold : m_folded) {
        for (auto same = place_of(known, fold.first_line); same != known.end() && same->first_line == fold.first_line; ++same) {
            // Several can start at one line; the nearest end is the one that was meant.
            if (std::abs(same->last_line - fold.last_line) <= 2) fold.last_line = same->last_line;
        }
    }
}

std::vector<Fold> Folding::outer() const {
    std::vector<Fold> out;
    for (const Fold& fold : m_folded) {
        if (out.empty() || fold.first_line > out.back().last_line) out.push_back(fold);
        else out.back().last_line = std::max(out.back().last_line, fold.last_line);
    }
    return out;
}

} // namespace guoi::editor
