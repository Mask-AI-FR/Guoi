// The row of tabs above the terminals.
#pragma once

#include "look/widgets.hpp"
#include "terminal/while_alive.hpp"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace guoi::terminal {

struct TabView {
    enum class Mark { none, running, done, failed }; // the small play sign of a run
    int id = 0;
    std::string name;
    Mark mark = Mark::none;
    bool rang = false; // the bell, and nobody has looked since
};

class TabRow : public std::enable_shared_from_this<TabRow> {
public:
    struct Hooks {
        std::function<void(int tab)> show;
        std::function<void(int tab)> close;
        std::function<void(int tab)> close_others;
        std::function<void(int tab, const std::string& name)> rename;
        std::function<void(int tab)> begin_rename; // calls begin_rename() below with its name
        std::function<void()> add;
        std::function<void()> hide;
    };
    explicit TabRow(Hooks hooks) : m_hooks(std::move(hooks)) {}

    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui, const std::vector<TabView>& tabs, int chosen);
    // The name turns into a field.
    void begin_rename(bamboo::Ui& ui, int tab, const std::string& name);

private:
    [[nodiscard]] bamboo::Element one(bamboo::Ui& ui, const TabView& tab, bool chosen);
    [[nodiscard]] bamboo::Element name_field(bamboo::Ui& ui);
    void add_pointer(bamboo::Ui& ui, bamboo::Element& element, const TabView& tab);
    void open_menu(bamboo::Ui& ui, int tab);
    void end_rename(bool keep);
    void leave_field(bool keep);
    void bring_into_view(bamboo::Ui& ui, bamboo::Rect tab);
    void follow_field(bamboo::Ui& ui);
    template <class Task>
    [[nodiscard]] auto callback(Task task) {
        return while_alive(weak_from_this(), std::move(task));
    }

    Hooks m_hooks;
    int m_under_pointer = 0;
    int m_renamed = 0; // the tab whose name is a field now
    std::string m_old_name;
    std::string m_new_name;
    bool m_field_was_used = false; // it had the keyboard: losing it ends the renaming
    int m_shown = 0;
    std::size_t m_count = 0;
    int m_tries = 0; // left, to bring the shown tab into view
    std::pair<float, float> m_widths; // of the shown tab and of the room, at the last look
    bamboo::Rect m_room{};
};

} // namespace guoi::terminal
