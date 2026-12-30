#include "editor/typing_run.hpp"

namespace guoi::editor {

namespace {
constexpr double kPause = 1.0;
} // namespace

bool TypingRun::goes_on(Kind kind, const Document& document, double now) const {
    if (m_kind == Kind::none || kind == Kind::none || now - m_time > kPause) return false;
    // A letter after a space starts the next word.
    if (kind != m_kind && !(m_kind == Kind::letters && kind == Kind::spaces)) return false;
    return document.version() == m_version && same_places(document.cursors(), m_cursors);
}

void TypingRun::note(Kind kind, const Document& document, double now) {
    m_kind = kind;
    m_time = now;
    m_version = document.version();
    m_cursors = document.cursors();
}

} // namespace guoi::editor
