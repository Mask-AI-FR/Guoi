#include "lsp/known_file.hpp"

#include "lsp/uri.hpp"

#include <algorithm>

namespace guoi::lsp {

namespace {

using json::Value;

constexpr std::size_t kMostSmallEdits = 100;
constexpr std::size_t kMostSteps = 60;

Value whole_text(const text::Text& text) { return Value::array({Value::object({{"text", text.str()}})}); }

// The words a change put in, looked up in the last text: the changes after it
// may have moved them. Nothing when one of those changed them again.
std::optional<std::string> inserted_by(std::size_t index, const std::vector<text::Change>& changes, const text::Text& now) {
    std::size_t from = changes[index].at;
    const std::size_t length = changes[index].added;
    for (std::size_t later = index + 1; later < changes.size(); ++later) {
        const text::Change& change = changes[later];
        if (change.at >= from + length) continue;
        if (change.at + change.removed > from) return std::nullopt;
        from = from + change.added - change.removed;
    }
    return now.slice(from, from + length);
}

std::size_t moved_end(std::size_t at, const text::Change& change) {
    if (at <= change.at) return at;
    if (at >= change.at + change.removed) return at + change.added - change.removed;
    return change.at + std::min(change.added, at - change.at);
}

// Words typed right before a problem push it along instead of joining it.
std::size_t moved_start(std::size_t at, const text::Change& change) {
    return at == change.at && change.removed == 0 ? at + change.added : moved_end(at, change);
}

} // namespace

json::Value small_edits(const text::Text& before, const text::Text& now, const std::vector<text::Change>& changes, Units units) {
    if (changes.empty() || changes.size() > kMostSmallEdits) return whole_text(now);
    Value out(json::Array{});
    text::Text text = before;
    for (std::size_t i = 0; i < changes.size(); ++i) {
        const text::Change& change = changes[i];
        std::optional<std::string> words = inserted_by(i, changes, now);
        if (!words || change.at + change.removed > text.size()) return whole_text(now);
        Places places(text, units);
        Value edit = Value::object({{"range", places.write(text::Range{change.start, change.old_end})}});
        text = text.replace(change.at, change.removed, *words);
        edit.set("text", std::move(*words));
        out.push(std::move(edit));
    }
    // A server with another text than ours would be wrong about everything.
    return text.size() == now.size() ? out : whole_text(now);
}

json::Value KnownFile::opening() const {
    return Value::object({{"textDocument", Value::object({{"uri", uri_of(m_path)}, {"languageId", m_language}, {"version", m_version}, {"text", m_text.str()}})}});
}

json::Value KnownFile::changed(json::Value edits) const {
    return Value::object({{"textDocument", Value::object({{"uri", uri_of(m_path)}, {"version", m_version}})}, {"contentChanges", std::move(edits)}});
}

std::optional<json::Value> KnownFile::change(const text::Text& now, const std::vector<text::Change>& changes, const Abilities& abilities) {
    m_steps.push_back({m_version, m_text, changes});
    if (m_steps.size() > kMostSteps) m_steps.pop_front();
    ++m_version;
    const text::Text before = std::exchange(m_text, now);
    if (abilities.sync == Abilities::Sync::small_edits) return changed(small_edits(before, now, changes, abilities.units));
    m_behind = abilities.sync == Abilities::Sync::whole_text;
    return std::nullopt;
}

std::optional<json::Value> KnownFile::waiting() {
    if (!std::exchange(m_behind, false)) return std::nullopt;
    return changed(whole_text(m_text));
}

KnownFile::Past KnownFile::past(std::optional<int> version) const {
    const auto start = std::find_if(m_steps.begin(), m_steps.end(), [version](const Step& step) { return version && step.version == *version; });
    // Unknown or very old: its places are taken as they are.
    if (start == m_steps.end()) return {m_text, {}};
    Past out{start->before, {}};
    for (auto step = start; step != m_steps.end(); ++step) out.since.insert(out.since.end(), step->changes.begin(), step->changes.end());
    return out;
}

text::Range moved(text::Range range, const KnownFile::Past& past, const text::Text& now) {
    if (past.since.empty()) return range;
    std::size_t start = past.then.offset(range.start);
    std::size_t end = past.then.offset(range.end);
    for (const text::Change& change : past.since) {
        start = moved_start(start, change);
        end = moved_end(end, change);
    }
    return {now.position(start), now.position(std::max(start, end))};
}

} // namespace guoi::lsp
