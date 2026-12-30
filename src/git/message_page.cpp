#include "git/message_page.hpp"

namespace guoi::git {

bamboo::Element message_page(bamboo::Ui& ui, const Message& message) {
    using bamboo::div;
    using bamboo::px;
    constexpr float kWidest = 320;
    bamboo::Element out = div().flex_col().items_center().justify_center().gap(6).grow().min_h(px(0)).px(16);
    if (!message.icon.empty()) out.child(look::icon(message.icon, 26, look::tokens().faint)).child(div().h(px(4)));
    const auto line = [](const std::string& words, bamboo::Color colour, float size) {
        bamboo::Element text = look::label(words, colour, size);
        return text.text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).text_align(bamboo::TextAlign::Center).max_w(px(kWidest)).leading(1.4f);
    };
    if (!message.title.empty()) out.child(line(message.title, look::tokens().text, look::kTextSize));
    if (!message.words.empty()) out.child(line(message.words, look::tokens().faint, 12.5f));
    if (!message.button.words.empty()) out.child(div().h(px(6))).child(look::button(ui, message.button));
    return out;
}

} // namespace guoi::git
