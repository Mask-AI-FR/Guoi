#include "editor/page.hpp"

#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <bamboo/core/frame.hpp>
#include <doctest/doctest.h>

#include <utility>

namespace guoi::test {

Page::Page(const std::string& text, const std::string& file)
    : document(text::Text(text)), syntax(syntax::language_for(file), [] { platform::repaint(); }), view("page", document, syntax), stage([this](bamboo::Ui& ui) { return build(ui); }) {
    look::close_overlays();
    look::load_fonts();
    view.focus();
    stage.draw();
}

bamboo::Element Page::build(bamboo::Ui& ui) {
    if (!std::exchange(m_connected, true)) {
        ui.add_global_key_handler([this](const bamboo::GlobalKeyEvent& event) {
            const std::vector<keys::Command> commands = view.commands();
            const keys::Command* command = keys::find(commands, event, view.focused() ? keys::Holder::code : keys::Holder::other);
            if (!command) return bamboo::KeyResult{};
            command->run();
            return bamboo::KeyResult{.handled = true, .suppress_text = true};
        });
    }
    bamboo::Element root = bamboo::div().flex_col().size_full();
    root.child(view.build(ui));
    root.child(look::overlays(ui));
    return root;
}

void Page::run(std::string_view command) {
    for (const keys::Command& one : view.commands()) {
        if (one.id != "editor." + std::string(command)) continue;
        one.run();
        stage.draw();
        return;
    }
    FAIL("no such command");
}

std::string Page::shows() const {
    std::string out = text();
    const text::Range range = view.selection();
    out.insert(document.text().offset(range.end), "»");
    out.insert(document.text().offset(range.start), "«");
    return out;
}

int Page::boxes(bamboo::Color colour) {
    const auto same = [&](const bamboo::Color& other) { return other.r == colour.r && other.g == colour.g && other.b == colour.b && other.a == colour.a; };
    int count = 0;
    const bamboo::Frame& frame = bamboo::detail::frame();
    for (bamboo::NodeId id = 0; id < frame.node_count(); ++id) {
        for (const bamboo::RectPaint& box : frame.node(id).paint_rects) count += same(box.color) ? 1 : 0;
    }
    return count;
}

void Page::settle() {
    platform::settle();
    stage.draw();
}

} // namespace guoi::test
