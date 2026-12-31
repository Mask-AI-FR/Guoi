#include "look/floating.hpp"

#include "look/tokens.hpp"

namespace guoi::look {

using bamboo::div;
using bamboo::px;

bamboo::Element floating_box(float width, float corner) {
    const Tokens& t = tokens();
    const bool dark = shade() == Shade::dark;
    bamboo::Element out = div().w(px(width)).flex_col().shrink(0).rounded(corner).bg(t.lift).border(1, t.edge);
    const bamboo::ShadowLayer near{0, 2, 6, 0, bamboo::with_alpha(bamboo::colors::black, dark ? 0.4f : 0.08f)};
    const bamboo::ShadowLayer far{0, 16, 40, 0, bamboo::with_alpha(bamboo::colors::black, dark ? 0.6f : 0.13f)};
    out.shadow_stack({far, near});
    // Without a click of its own, a press here would count for the catcher below.
    // It does nothing, so the mouse stays an arrow.
    return out.on_click([] {}).on_right_click([](float, float) {}).press_keeps_focus().cursor(bamboo::Cursor::Arrow);
}

bamboo::Element catcher(float width, float height) {
    // An arrow: a click beside the menu closes it, but there is nothing to press.
    bamboo::Element out = div().absolute().left(0).top(0).w(px(width)).h(px(height)).press_keeps_focus().cursor(bamboo::Cursor::Arrow);
    return out.on_wheel([](float, float) { return true; });
}

} // namespace guoi::look
