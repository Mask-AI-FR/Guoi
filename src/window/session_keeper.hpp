// Writes down how the folder looks: some seconds after something changed, and
// at the end.
#pragma once

#include "window/in_order.hpp"
#include "window/lifetime.hpp"
#include "window/session.hpp"

#include <filesystem>
#include <functional>

namespace guoi::window {

class SessionKeeper {
public:
    SessionKeeper(std::filesystem::path file, std::function<Session()> collect) : m_file(std::move(file)), m_collect(std::move(collect)) {}

    void changed();
    void write_and_wait();

private:
    std::filesystem::path m_file;
    std::function<Session()> m_collect;
    InOrder m_disk;
    bool m_waiting = false;
    Lifetime m_lifetime;
};

} // namespace guoi::window
