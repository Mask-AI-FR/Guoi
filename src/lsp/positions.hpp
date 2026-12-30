// Places in a text, the way language servers count: by default in UTF-16
// units, in bytes when the server agreed to that.
#pragma once

#include "json/json.hpp"
#include "text/text.hpp"

#include <string>

namespace guoi::lsp {

enum class Units { utf16, bytes };

// Translates places of one text. Keeps the last line it looked at, because the
// answers of servers often speak about the same line many times.
class Places {
public:
    Places(text::Text text, Units units) : m_text(std::move(text)), m_units(units) {}

    [[nodiscard]] json::Value write(text::Position at);
    [[nodiscard]] json::Value write(text::Range range);
    // Never points outside the text, whatever the server says.
    [[nodiscard]] text::Position read(const json::Value& position);
    [[nodiscard]] text::Range read_range(const json::Value& range);

    [[nodiscard]] const text::Text& text() const { return m_text; }
    [[nodiscard]] Units units() const { return m_units; }

private:
    const std::string& line(int number);

    text::Text m_text;
    Units m_units;
    int m_line_number = -1;
    std::string m_line;
};

} // namespace guoi::lsp
