#include "lsp/wire.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>

namespace guoi::lsp {

namespace {

constexpr std::string_view kLength = "content-length:";
constexpr std::size_t kLongestHeader = 4096;

char lower(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }

std::size_t find_length(std::string_view text) {
    const auto at = std::search(text.begin(), text.end(), kLength.begin(), kLength.end(), [](char a, char b) { return lower(a) == b; });
    return at == text.end() ? std::string_view::npos : static_cast<std::size_t>(at - text.begin());
}

struct HeaderEnd {
    std::size_t at = std::string_view::npos;
    std::size_t bytes = 0;
};

// The standard says \r\n, but a script that prints \n is easy to understand too.
HeaderEnd end_of_header(std::string_view text) {
    const std::size_t proper = text.find("\r\n\r\n");
    const std::size_t plain = text.find("\n\n");
    return proper <= plain ? HeaderEnd{proper, 4} : HeaderEnd{plain, 2};
}

} // namespace

std::string framed(std::string_view body) {
    std::string out = "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n";
    out += body;
    return out;
}

// True when it is worth looking again: a header was read, or nonsense dropped.
bool Unframer::read_header() {
    const std::string_view rest = std::string_view(m_waiting).substr(m_read);
    const std::size_t start = find_length(rest);
    if (start == std::string_view::npos) {
        // The end may be the first half of the word.
        if (rest.size() > kLength.size()) m_read += rest.size() - kLength.size();
        return false;
    }
    const std::string_view header = rest.substr(start);
    const HeaderEnd end = end_of_header(header);
    if (end.at == std::string_view::npos) {
        if (header.size() <= kLongestHeader) return false;
        m_read += start + kLength.size(); // no header is that long: nonsense
        return true;
    }
    std::string_view number = header.substr(kLength.size());
    while (number.starts_with(' ')) number.remove_prefix(1);
    std::size_t length = 0;
    const auto [stop, error] = std::from_chars(number.data(), number.data() + number.size(), length);
    if (error != std::errc() || (*stop != '\r' && *stop != '\n')) {
        m_read += start + kLength.size();
        return true;
    }
    m_read += start + end.at + end.bytes;
    if (length > m_largest) m_skip = length;
    else m_length = length;
    return true;
}

void Unframer::take(std::string_view bytes, const std::function<void(std::string_view body)>& message) {
    m_waiting += bytes;
    while (true) {
        if (m_skip > 0) {
            const std::size_t dropped = std::min(m_skip, m_waiting.size() - m_read);
            m_skip -= dropped;
            m_read += dropped;
            if (m_skip > 0) break;
        }
        if (!m_length) {
            if (!read_header()) break;
            continue;
        }
        if (m_waiting.size() - m_read < *m_length) break;
        const std::string_view body = std::string_view(m_waiting).substr(m_read, *m_length);
        m_read += *m_length;
        m_length.reset();
        message(body);
    }
    m_waiting.erase(0, m_read);
    m_read = 0;
}

} // namespace guoi::lsp
