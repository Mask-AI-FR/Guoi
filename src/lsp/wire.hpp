// How messages travel between Guoi and a language server: a header that says
// how long the message is, an empty line, then that many bytes of JSON.
#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace guoi::lsp {

[[nodiscard]] std::string framed(std::string_view body);

// Cuts the bytes that arrive into messages again. Whatever stands between two
// messages is dropped: some servers print a greeting or a warning there.
class Unframer {
public:
    // A bigger message is dropped too, so that a server gone mad does not fill
    // the memory. The next one is read as usual.
    explicit Unframer(std::size_t largest = 64u << 20) : m_largest(largest) {}

    void take(std::string_view bytes, const std::function<void(std::string_view body)>& message);

private:
    [[nodiscard]] bool read_header();

    std::size_t m_largest;
    std::string m_waiting;
    std::size_t m_read = 0;             // of m_waiting, already used
    std::optional<std::size_t> m_length; // of the message that is arriving
    std::size_t m_skip = 0;             // bytes of a dropped message still to come
};

} // namespace guoi::lsp
