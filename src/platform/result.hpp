// A value, or the reason there is none, written for the person at the screen.
#pragma once

#include <optional>
#include <string>
#include <utility>

namespace guoi::platform {

template <class T>
class Result {
public:
    Result(T value) : m_value(std::move(value)) {}
    [[nodiscard]] static Result failed(std::string reason) {
        Result out;
        out.m_reason = std::move(reason);
        return out;
    }

    [[nodiscard]] explicit operator bool() const { return m_value.has_value(); }
    [[nodiscard]] T& operator*() { return *m_value; }
    [[nodiscard]] const T& operator*() const { return *m_value; }
    [[nodiscard]] T* operator->() { return &*m_value; }
    [[nodiscard]] const T* operator->() const { return &*m_value; }
    [[nodiscard]] const std::string& reason() const { return m_reason; }

private:
    Result() = default;
    std::optional<T> m_value;
    std::string m_reason;
};

// For work that gives nothing back but can fail.
struct Done {};

} // namespace guoi::platform
