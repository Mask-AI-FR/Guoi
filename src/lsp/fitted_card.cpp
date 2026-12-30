#include "lsp/fitted_card.hpp"

#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace guoi::lsp {

using bamboo::div;
using bamboo::px;

namespace {

constexpr float kHighest = 320;
constexpr float kBorder = 1;

} // namespace

struct FittedCard::State : std::enable_shared_from_this<FittedCard::State> {
    editor::View& view;
    std::string id;
    Content content;
    float height = 0; // of what is in it, 0 = not known yet
    bool shown = false;
    bool from_top = false; // something new starts at its first line

    State(editor::View& v, std::string name) : view(v), id(std::move(name)) {}

    void place() {
        editor::Card card;
        card.at = content.at;
        card.above = true;
        card.width = content.width;
        card.height = std::min(height, kHighest) + 2 * kBorder;
        card.shift = content.shift;
        card.build = [weak = weak_from_this()](bamboo::Ui& ui) {
            const auto self = weak.lock();
            return self && self->shown ? self->draw(ui) : div();
        };
        view.show_card(id, std::move(card));
        platform::repaint();
    }

    bamboo::Element draw(bamboo::Ui& ui) {
        const look::Tokens& t = look::tokens();
        if (std::exchange(from_top, false)) ui.set_scroll_offset(id, 0);
        bamboo::Element inside = div().flex_col().shrink(0).child(content.build(ui));
        inside.on_layout([weak = weak_from_this()](bamboo::Rect box) {
            if (const auto self = weak.lock()) self->laid_out(box.h);
        });
        bamboo::Element out = div().flex_col().w(px(content.width)).h(px(std::min(height, kHighest) + 2 * kBorder));
        // It stands right over a line somebody reads: a wide shadow would darken it.
        const bamboo::ShadowLayer shadow{0, 2, 8, 0, bamboo::with_alpha(t.shadow, look::shade() == look::Shade::dark ? 0.4f : 0.1f)};
        out.rounded(10).border(kBorder, t.edge).bg(t.raise).shadow_stack({shadow}).clip();
        if (height == 0) out.opacity(0);
        return out.child(look::scroll_area(id).child(std::move(inside)));
    }

    void laid_out(float now) {
        if (!shown || std::abs(now - height) < 0.5f) return;
        height = now;
        place();
    }
};

FittedCard::FittedCard(editor::View& view, std::string id) : m_state(std::make_shared<State>(view, std::move(id))) {}

FittedCard::~FittedCard() { hide(); }

void FittedCard::show(Content content) {
    State& state = *m_state;
    state.from_top = !state.shown || state.content.at != content.at;
    // More of the same keeps its height until the new one is known, so nothing blinks.
    if (state.from_top) state.height = 0;
    state.content = std::move(content);
    state.shown = true;
    state.place();
}

void FittedCard::hide() {
    if (!std::exchange(m_state->shown, false)) return;
    m_state->view.hide_card(m_state->id);
    m_state->content.build = nullptr;
    platform::repaint();
}

bool FittedCard::shown() const { return m_state->shown; }

} // namespace guoi::lsp
