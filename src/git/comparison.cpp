#include "git/comparison.hpp"

#include "syntax/language.hpp"
#include "text/columns.hpp"

#include <algorithm>
#include <filesystem>

namespace guoi::git {

namespace {

int widest_of(const std::vector<std::string_view>& lines) {
    int out = 0;
    for (const std::string_view line : lines) {
        const std::string_view shown = shown_line(line).substr(0, kLongestShown);
        // A character never takes more cells than bytes, but a tab does.
        const bool may_be_wider = static_cast<int>(shown.size()) > out || shown.find('\t') != std::string_view::npos;
        if (may_be_wider) out = std::max(out, text::cell_of_byte(shown, static_cast<int>(shown.size()), kTab));
    }
    return std::min(out, kLongestShown);
}

} // namespace

std::string_view shown_line(std::string_view line) { return has_break(line) ? line.substr(0, line.size() - 1) : line; }
bool has_break(std::string_view line) { return line.ends_with('\n'); }

std::shared_ptr<const Comparison> compare(Versions versions) {
    auto out = std::make_shared<Comparison>();
    out->versions = std::move(versions);
    if (out->versions.binary || out->versions.too_big || !out->versions.only.empty()) return out;
    out->before_text = out->versions.before.str();
    out->now_text = out->versions.now.str();
    out->before = split_lines(out->before_text);
    out->now = split_lines(out->now_text);
    out->blocks = line_difference(out->before, out->now);
    out->marks = mark_words(out->before, out->now, out->blocks);
    out->widest = std::max(widest_of(out->before), widest_of(out->now));
    return out;
}

std::shared_ptr<const Colours> colours_of(const Comparison& comparison, const std::string& path) {
    auto out = std::make_shared<Colours>();
    const std::filesystem::path file = path;
    const std::string first_line = comparison.versions.now.line(0);
    const syntax::Language& language = syntax::language_for(file, first_line);
    if (&language == &syntax::plain_text()) return out;
    out->before = syntax::colour(language, comparison.versions.before);
    out->now = syntax::colour(language, comparison.versions.now);
    return out;
}

} // namespace guoi::git
