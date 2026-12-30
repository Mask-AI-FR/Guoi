// A picture: in its own size, smaller when the window has no room for that,
// and closer when somebody wants to see more.
#pragma once

#include "window/content.hpp"
#include "window/lifetime.hpp"
#include "window/page.hpp"

#include <optional>
#include <string>
#include <vector>

namespace guoi::window {

class PicturePage final : public Page {
public:
    PicturePage(std::string path, PictureContent picture);
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui) override;
    bool zoom(int steps) override;
    void changed_on_disk(const std::vector<std::string>& paths) override;

private:
    struct Sheet {
        std::string path; // the name bamboui knows it by; empty: not unpacked yet
        PictureContent picture;
    };
    enum class State { opening, shown, damaged };

    [[nodiscard]] float wide() const { return static_cast<float>(m_sheet.picture.width) * scale(); }
    [[nodiscard]] float high() const { return static_cast<float>(m_sheet.picture.height) * scale(); }
    [[nodiscard]] float fitting() const; // the scale at which all of it is seen
    [[nodiscard]] float scale() const { return m_scale > 0 ? m_scale : fitting(); }
    [[nodiscard]] std::string scroll_key() const { return "picture " + m_path; }
    void want_scale(float scale);
    void take_scale(bamboo::Ui& ui);
    void keep_middle(bamboo::Ui& ui);
    void take_in(const Content& content);
    void load(bamboo::Ui& ui, Sheet next);
    [[nodiscard]] bamboo::Element sheet(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element area(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element foot(bamboo::Ui& ui);

    std::string m_path;
    Sheet m_sheet;
    std::optional<Sheet> m_next;
    int m_loads = 0; // an older picture that is ready later must not win
    State m_state = State::opening;
    float m_scale = 0; // 1: its own size; 0: whatever fits
    std::optional<float> m_wanted;
    // What the middle of the view shows, in parts of the picture, and how often
    // the view still has to be moved there.
    float m_middle_x = 0;
    float m_middle_y = 0;
    int m_tries = 0;
    bamboo::Rect m_room;
    Lifetime m_lifetime;
};

} // namespace guoi::window
