// Callbacks for the window that do nothing once their owner is gone. The
// window keeps the picture it drew last for a moment, with its callbacks.
#pragma once

#include <memory>
#include <type_traits>
#include <utility>

namespace guoi::terminal {

// `task` gets the owner, then what the window hands over.
template <class Owner, class Task>
[[nodiscard]] auto while_alive(std::weak_ptr<Owner> owner, Task task) {
    return [owner = std::move(owner), task = std::move(task)](auto... values) {
        using Result = std::invoke_result_t<const Task&, Owner&, decltype(values)...>;
        const std::shared_ptr<Owner> own = owner.lock();
        if constexpr (std::is_void_v<Result>) {
            if (own) task(*own, values...);
        } else {
            return own ? task(*own, values...) : Result{};
        }
    };
}

} // namespace guoi::terminal
