#include "look/icons.hpp"

#include "look/file_icons.hpp"
#include "look/line_icons.hpp"
#include "look/logo.hpp"

#include <cstdio>
#include <map>

namespace guoi::look {

namespace {

bamboo::Element box(float size) {
    return bamboo::div().w(bamboo::px(size)).h(bamboo::px(size)).shrink(0);
}

// Kept as finished SVG: a tree of files asks for the same few icons for every row.
const std::string& line_icon_svg(std::string_view name) {
    static std::map<std::string, std::string, std::less<>> made;
    const auto found = made.find(name);
    if (found != made.end()) return found->second;
    const std::string_view shapes = line_icon_shapes(name);
    if (shapes.empty()) std::fprintf(stderr, "Guoi has no icon named \"%.*s\"\n", static_cast<int>(name.size()), name.data());
    // The drawing library fills every shape unless a group around it says no.
    std::string svg = shapes.empty() ? std::string()
                                     : "<svg xmlns='http://www.w3.org/2000/svg' width='24' height='24' viewBox='0 0 24 24'><g fill='none'>" +
                                           std::string(shapes) + "</g></svg>";
    return made.emplace(name, std::move(svg)).first->second;
}

} // namespace

bamboo::Element icon(std::string_view name, float size, Color colour) {
    const std::string& svg = line_icon_svg(name);
    bamboo::Element out = box(size);
    if (!svg.empty()) out.icon_svg(svg).icon_tint(colour);
    return out;
}

bamboo::Element file_icon(std::string_view file_name, float size) {
    const auto svg = file_icon_svg(file_icon_name(file_name, shade()));
    if (!svg) return icon("File", size, tokens().soft);
    return box(size).icon_svg(*svg);
}

const std::string& logo_svg(float size) {
    // Small, the mark needs more of the tile to stay readable.
    static const std::string big(kLogo);
    static const std::string small = [] {
        std::string svg(kLogo);
        const std::size_t at = svg.find("scale(0.8)");
        return at == std::string::npos ? svg : svg.replace(at, 10, "scale(0.9)");
    }();
    return size < 40 ? small : big;
}

bamboo::Element logo(float size) { return box(size).icon_svg(logo_svg(size)); }

} // namespace guoi::look
