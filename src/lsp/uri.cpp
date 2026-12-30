#include "lsp/uri.hpp"

#include <cctype>
#include <optional>

namespace guoi::lsp {

namespace {

bool stays_as_it_is(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || std::string_view("/-_.~").find(c) != std::string_view::npos; }

std::optional<int> digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return std::nullopt;
}

} // namespace

std::string uri_of(std::string_view path) {
    static constexpr std::string_view kDigits = "0123456789ABCDEF";
    std::string out = "file://";
    for (const char c : path) {
        if (stays_as_it_is(c)) {
            out += c;
            continue;
        }
        const auto byte = static_cast<unsigned char>(c);
        out += '%';
        out += kDigits[byte >> 4];
        out += kDigits[byte & 15];
    }
    return out;
}

std::string path_of(std::string_view uri) {
    if (!uri.starts_with("file:")) return {};
    uri.remove_prefix(5);
    if (uri.starts_with("//")) {
        uri.remove_prefix(2);
        if (uri.starts_with("localhost/")) uri.remove_prefix(9);
    }
    if (!uri.starts_with('/')) return {}; // on another computer
    std::string out;
    for (std::size_t i = 0; i < uri.size(); ++i) {
        const auto high = uri[i] == '%' && i + 2 < uri.size() ? digit(uri[i + 1]) : std::nullopt;
        const auto low = high ? digit(uri[i + 2]) : std::nullopt;
        if (low) {
            out += static_cast<char>(*high * 16 + *low);
            i += 2;
        } else {
            out += uri[i];
        }
    }
    // Would end the name early for the system, but not for us.
    return out.find('\0') == std::string::npos ? out : std::string();
}

} // namespace guoi::lsp
