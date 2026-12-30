// Letting go of texts. Nothing that is not saved goes away without a question.
#pragma once

#include "look/widgets.hpp"
#include "window/lifetime.hpp"
#include "window/open_files.hpp"
#include "window/saver.hpp"

#include <functional>
#include <vector>

namespace guoi::window {

class Closing {
public:
    Closing(OpenFiles& files, Saver& saver, std::function<void(look::Question)> ask)
        : m_files(files), m_saver(saver), m_ask(std::move(ask)) {}

    void close(const std::vector<int>& tabs);
    // For the window, and for opening another folder: `then` runs when every
    // text is saved or given up. Not at all when the user wants to stay.
    void leave(const std::function<void()>& then);

private:
    [[nodiscard]] bool waits(const std::vector<TextFile*>& unsaved, const std::function<void()>& again);
    void ask(const std::vector<TextFile*>& unsaved, const std::function<void()>& again, const std::function<void()>& give_up);

    OpenFiles& m_files;
    Saver& m_saver;
    std::function<void(look::Question)> m_ask;
    bool m_waits = false; // for a write that is on its way
    Lifetime m_lifetime;
};

// "orders.py, prices.py and New file"
[[nodiscard]] std::string listed(const std::vector<std::string>& names);

} // namespace guoi::window
