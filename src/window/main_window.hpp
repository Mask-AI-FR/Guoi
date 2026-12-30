// The whole window: draws the frame and hands keys to the right place.
#pragma once

#include "window/beginning.hpp"

#include <bamboo/core/app.hpp>

#include <memory>
#include <string>
#include <vector>

namespace guoi::window {

class TextFile;

class MainWindow {
public:
    explicit MainWindow(bamboo::Ui& ui);
    ~MainWindow();
    MainWindow(const MainWindow&) = delete;
    MainWindow& operator=(const MainWindow&) = delete;

    // What the window shows first; until then it is the welcome page.
    void begin(const Beginning& beginning);
    [[nodiscard]] bamboo::Element build();
    // False keeps the window open, because a question has to be answered first.
    [[nodiscard]] bool may_close();
    void dropped(const std::vector<std::string>& paths);
    void focus_changed(bool focused);

    // What the tabs say, for tests.
    [[nodiscard]] std::vector<std::string> tab_names() const;
    [[nodiscard]] std::string shown_name() const;
    [[nodiscard]] std::vector<TextFile*> texts() const;

private:
    struct State;
    std::unique_ptr<State> m_state;
};

} // namespace guoi::window
