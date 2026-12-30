#include "window/still_pages.hpp"

#include "look/widgets.hpp"
#include "window/content.hpp"

#include <filesystem>
#include <utility>

namespace guoi::window {

namespace {

using bamboo::Element;
using bamboo::div;
using look::tokens;

Element in_the_middle() { return div().flex_col().items_center().justify_center().gap(8).size_full().bg(tokens().slab); }

} // namespace

Element WaitingPage::build(bamboo::Ui&) { return in_the_middle().child(look::label("Opening " + m_name, tokens().faint)); }

Element OtherPage::build(bamboo::Ui&) {
    const std::string name = std::filesystem::path(m_path).filename().string();
    Element out = in_the_middle();
    out.child(look::file_icon(name, 40));
    out.child(div().h(bamboo::px(4)));
    out.child(look::label(name, tokens().text, 15));
    out.child(look::label(m_kind + ", " + shown_size(m_size), tokens().faint));
    return out;
}

} // namespace guoi::window
