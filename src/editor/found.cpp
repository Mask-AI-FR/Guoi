#include "editor/found.hpp"

#include <functional>
#include <string_view>

namespace guoi::editor {

namespace {

constexpr std::size_t kBetweenLooks = 4096; // places, until it asks whether to stop

struct Ending {
    bool more = false;
    std::string trouble;
};

Ending each_place(std::string_view bytes, const text::SearchFor& wanted, const Stop& stop, const std::function<void(const text::Match&)>& take) {
    text::Matcher matcher(wanted);
    if (!matcher.trouble().empty()) return {false, matcher.trouble()};
    Ending out;
    std::size_t count = 0;
    const auto how = matcher.each(bytes, [&](const text::Match& match) {
        if (count == kMostPlaces) return !(out.more = true);
        if (++count % kBetweenLooks == 0 && stop && *stop) return false;
        take(match);
        return true;
    }, stop.get());
    if (how == text::Matcher::End::too_hard) out.trouble = "This pattern takes too long. Try one that is more exact.";
    return out;
}

std::optional<std::string> replacement_in(std::string_view bytes, const text::SearchFor& wanted, const std::string& with, const Found& place) {
    std::optional<std::string> out;
    text::Matcher(wanted).each(bytes, [&](const text::Match& match) {
        if (match.start < place.from) return true;
        if (match.start == place.from && match.end == place.to) out = text::fill_in(with, match.groups);
        return false;
    });
    return out;
}

} // namespace

Places places_of(const text::Text& text, const text::SearchFor& wanted, const Stop& stop) {
    Places out;
    if (wanted.words.empty()) return out;
    Ending ending = each_place(text.str(), wanted, stop, [&out](const text::Match& match) { out.list.push_back({match.start, match.end}); });
    out.more = ending.more;
    out.trouble = std::move(ending.trouble);
    // Half of the places would look as if they were all.
    if (!out.trouble.empty()) out.list.clear();
    return out;
}

Replaced replaced_all(const text::Text& text, const text::SearchFor& wanted, const std::string& with, const Stop& stop) {
    Replaced out;
    if (wanted.words.empty()) return out;
    std::vector<text::Edit> edits;
    Ending ending = each_place(text.str(), wanted, stop, [&](const text::Match& match) {
        edits.push_back({match.start, match.end - match.start, wanted.pattern ? text::fill_in(with, match.groups) : with});
    });
    out.more = ending.more;
    out.trouble = std::move(ending.trouble);
    if (!out.trouble.empty()) return out;
    out.count = edits.size();
    out.text = edited(text, std::move(edits));
    return out;
}

std::optional<std::string> replacement_at(const text::Text& text, const text::SearchFor& wanted, const std::string& with, const Found& place) {
    if (!wanted.pattern) return with;
    // Its own lines are enough for nearly every pattern. One that goes over many
    // lines may need all that comes before.
    const std::size_t start = text.line_start(text.line_at(place.from));
    const std::size_t end = text.line_end(text.line_at(place.to));
    if (auto here = replacement_in(text.slice(start, end), wanted, with, {place.from - start, place.to - start})) return here;
    return replacement_in(text.str(), wanted, with, place);
}

} // namespace guoi::editor
