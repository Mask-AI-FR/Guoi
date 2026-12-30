#include "lsp/positions.hpp"

#include "text/columns.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace guoi::lsp {

const std::string& Places::line(int number) {
    if (std::exchange(m_line_number, number) != number) m_line = m_text.line(number);
    return m_line;
}

json::Value Places::write(text::Position at) {
    const int column = m_units == Units::bytes ? at.column : text::utf16_of_byte(line(at.line), at.column);
    return json::Value::object({{"line", at.line}, {"character", column}});
}

json::Value Places::write(text::Range range) {
    json::Value start = write(range.start);
    return json::Value::object({{"start", std::move(start)}, {"end", write(range.end)}});
}

text::Position Places::read(const json::Value& position) {
    const std::int64_t wanted = position["line"].as_int();
    if (wanted < 0) return {};
    if (wanted >= m_text.line_count()) return m_text.position(m_text.size()); // "to the end" is often said this way
    const int number = static_cast<int>(wanted);
    const std::string& words = line(number);
    // In a line of n bytes there are at most n units.
    const int units = static_cast<int>(std::clamp<std::int64_t>(position["character"].as_int(), 0, static_cast<std::int64_t>(words.size())));
    return {number, m_units == Units::bytes ? units : text::byte_of_utf16(words, units)};
}

text::Range Places::read_range(const json::Value& range) {
    const text::Position start = read(range["start"]);
    return {start, std::max(start, read(range["end"]))};
}

} // namespace guoi::lsp
