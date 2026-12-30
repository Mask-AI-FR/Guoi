// Lets a callback that comes late find out that its owner is gone.
#pragma once

#include <memory>
#include <utility>

namespace guoi::window {

// Keep one in the owner, as its last member. Window thread only.
class Lifetime {
public:
    // The same function, but it does nothing once the owner is gone.
    template <class Function>
    [[nodiscard]] auto guard(Function function) const {
        return [here = std::weak_ptr<char>(m_here), function = std::move(function)](auto&&... values) mutable {
            if (!here.expired()) function(std::forward<decltype(values)>(values)...);
        };
    }

private:
    std::shared_ptr<char> m_here = std::make_shared<char>();
};

} // namespace guoi::window
