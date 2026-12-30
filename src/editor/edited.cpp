#include "editor/edited.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

namespace guoi::editor {

namespace {

// Past this many, one big edit is faster for everybody who listens.
constexpr std::size_t kManyEdits = 500;

// One edit that does the same as all of them.
text::Edit combined(const text::Text& text, const std::vector<text::Edit>& edits) {
    text::Edit out{edits.front().at, 0, {}};
    std::size_t at = out.at;
    for (const text::Edit& edit : edits) {
        text.each_block(at, edit.at, [&out](std::string_view block) { out.inserted.append(block); });
        out.inserted += edit.inserted;
        at = edit.at + edit.removed;
    }
    out.removed = at - out.at;
    return out;
}

// Bytes that are the same from the start on, block after block: two texts of
// megabytes are compared in a moment.
std::size_t common_start(const text::Text& a, const text::Text& b) {
    const std::size_t shorter = std::min(a.size(), b.size());
    for (std::size_t at = 0; at < shorter;) {
        std::string_view x = a.block_at(at);
        std::string_view y = b.block_at(at);
        x = x.substr(0, y.size());
        y = y.substr(0, x.size());
        if (x != y) return at + static_cast<std::size_t>(std::mismatch(x.begin(), x.end(), y.begin()).first - x.begin());
        at += x.size();
    }
    return shorter;
}

std::size_t common_end(const text::Text& a, const text::Text& b, std::size_t most) {
    constexpr std::size_t kPart = 4096;
    for (std::size_t same = 0; same < most;) {
        const std::size_t size = std::min(kPart, most - same);
        const std::string x = a.slice(a.size() - same - size, a.size() - same);
        const std::string y = b.slice(b.size() - same - size, b.size() - same);
        if (x != y) return same + static_cast<std::size_t>(std::mismatch(x.rbegin(), x.rend(), y.rbegin()).first - x.rbegin());
        same += size;
    }
    return most;
}

bool cuts_character(const text::Text& text, std::size_t at) {
    const std::string_view here = text.block_at(at);
    return !here.empty() && (static_cast<unsigned char>(here.front()) & 0xC0) == 0x80;
}

} // namespace

Edited edited(const text::Text& text, std::vector<text::Edit> edits) {
    edits = in_order(std::move(edits), text.size());
    Edited out{text, text, {}, Moves(edits)};
    if (edits.size() > kManyEdits) edits = {combined(text, edits)};
    out.changes.reserve(edits.size());
    // From the end to the start: no edit moves the place of the next one.
    for (auto edit = edits.rbegin(); edit != edits.rend(); ++edit) {
        auto [after, change] = out.after.apply(*edit);
        out.after = std::move(after);
        out.changes.push_back(change);
    }
    return out;
}

Edited difference(const text::Text& before, const text::Text& after) {
    std::size_t start = common_start(before, after);
    while (start > 0 && (cuts_character(before, start) || cuts_character(after, start))) --start;
    std::size_t end = common_end(before, after, std::min(before.size(), after.size()) - start);
    while (end > 0 && cuts_character(before, before.size() - end)) --end;
    text::Change change;
    change.at = start;
    change.removed = before.size() - start - end;
    change.added = after.size() - start - end;
    if (change.removed == 0 && change.added == 0) return {before, before, {}, {}};
    // What is the same is kept once for both. With nearly nothing in common
    // there is nothing to share, and the new text is there already.
    if (change.added < after.size() / 2) return edited(before, {{start, change.removed, after.slice(start, start + change.added)}});
    change.start = before.position(start);
    change.old_end = before.position(start + change.removed);
    change.new_end = after.position(start + change.added);
    Edited out{before, after, {change}, {}};
    out.moves.add(change.at, change.removed, change.added);
    return out;
}

} // namespace guoi::editor
