// Slow work that has to happen one after the other, such as writing a file and
// then deleting it. The window does not wait for it.
#pragma once

#include <functional>
#include <memory>

namespace guoi::window {

class InOrder {
public:
    InOrder();
    void add(std::function<void()> task);
    // Waits until everything added is done. For the end of the window.
    void finish();

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::window
