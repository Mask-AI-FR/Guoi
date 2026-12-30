// The window a Stage pretends to be. Only stage.cpp uses it.
#pragma once

#include <bamboo/core/app.hpp>

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace guoi::test {

// A wish for the keyboard. It comes true with the next build, like in bamboui.
struct FocusWish {
    std::string key;
    bool is_field = false;
    struct Text {
        std::string text;
        std::size_t from = 0;
        std::size_t to = 0;
    };
    std::optional<Text> text; // from Ui::edit_text()
};

class StageUi final : public bamboo::Ui {
public:
    bamboo::Ui* inner = nullptr; // the hidden screen; valid while it draws and after
    float wide = 0;
    float high = 0;
    bool dirty = false;
    bamboo::PointerPosition pointer;
    std::string field;   // the text field that has the keyboard, or
    std::string surface; // the surface that has it
    std::optional<FocusWish> wish;
    std::string clipboard;
    int held = 0; // Ctrl, Shift and the like
    std::vector<std::pair<bamboo::GlobalKeyHandlerId, bamboo::GlobalKeyHandler>> handlers;

    bamboo::Theme& theme() override { return bamboo::Theme::current(); }
    bamboo::ComponentRegistry& components() override { return inner->components(); }
    float scale() const override { return 1; }
    float width() const override { return wide; }
    float height() const override { return high; }
    bamboo::PointerPosition pointer_position() const override { return pointer; }
    int held_modifiers() const override { return held; }
    void request_repaint() override { dirty = true; }
    bamboo::Element find(std::string_view key) override { return inner->find(key); }

    void focus_edit(std::string key) override { wish = FocusWish{std::move(key), true, {}}; dirty = true; }
    void request_focus(std::string key) override { wish = FocusWish{std::move(key), false, {}}; dirty = true; }
    void edit_text(std::string key, std::string text, uint32_t from, uint32_t to) override {
        wish = FocusWish{std::move(key), true, FocusWish::Text{std::move(text), from, to}};
        dirty = true;
    }
    bool surface_focused(std::string_view key) const override { return !key.empty() && surface == key; }
    std::string_view focused_surface_key() const override { return surface; }
    std::string_view focused_edit_key() const override { return field; }
    bool text_input_focused() const override { return !field.empty(); }

    bamboo::GlobalKeyHandlerId add_global_key_handler(bamboo::GlobalKeyHandler handler) override {
        handlers.emplace_back(++m_last_id, std::move(handler));
        return m_last_id;
    }
    void remove_global_key_handler(bamboo::GlobalKeyHandlerId id) override {
        std::erase_if(handlers, [id](const auto& one) { return one.first == id; });
    }
    void set_clipboard_text(const std::string& text) override { clipboard = text; }
    std::string get_clipboard_text() const override { return clipboard; }

    void show_overlay(std::string id, const bamboo::Props& props, float x, float y) override { inner->show_overlay(std::move(id), props, x, y); }
    void hide_overlay() override { inner->hide_overlay(); }
    float scroll_offset(std::string_view key) override { return inner ? inner->scroll_offset(key) : 0; }
    float scroll_offset_x(std::string_view key) override { return inner ? inner->scroll_offset_x(key) : 0; }
    float scroll_max(std::string_view key) override { return inner ? inner->scroll_max(key) : 0; }
    void set_scroll_offset(std::string_view key, float y) override { if (inner) inner->set_scroll_offset(key, y); }
    void set_scroll_offset_x(std::string_view key, float x) override { if (inner) inner->set_scroll_offset_x(key, x); }
    void scroll_to_bottom(std::string_view key) override { if (inner) inner->scroll_to_bottom(key); }
    bool scroll_into_view(std::string_view key, float margin) override; // at once, not smoothly

private:
    bamboo::GlobalKeyHandlerId m_last_id = 0;
};

} // namespace guoi::test
