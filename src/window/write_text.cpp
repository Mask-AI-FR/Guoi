#include "window/write_text.hpp"

#include "platform/files.hpp"

namespace guoi::window {

Written write_text(const WriteJob& job) {
    Written out;
    const std::string bytes = text::to_bytes(job.text, job.format, &out.lost);
    if (out.lost > 0 && !job.lose_signs) {
        out.outcome = Written::Outcome::signs_missing;
        out.reason = "Its encoding has no place for some characters";
        return out;
    }
    const std::uint64_t now = platform::stamp(job.path);
    if (now != 0 && now != job.stamp && !job.over_changes) {
        // Touched, or changed there and back: nobody loses anything then.
        const platform::Result<std::string> there = platform::read_file(job.path);
        if (!there || *there != bytes) {
            out.outcome = Written::Outcome::changed_on_disk;
            out.reason = "Another program changed it";
            return out;
        }
    }
    const platform::Result<platform::Done> written = platform::write_file(job.path, bytes);
    if (!written) {
        out.reason = written.reason();
        return out;
    }
    out.outcome = Written::Outcome::done;
    out.stamp = platform::stamp(job.path);
    return out;
}

TextEdits trim_ends(const text::Text& text, text::Position caret) {
    TextEdits out;
    for (int i = 0; i < text.line_count(); ++i) {
        const std::string line = text.line(i);
        const std::size_t last = line.find_last_not_of(" \t");
        const int keep = last == std::string::npos ? 0 : static_cast<int>(last) + 1;
        const int length = static_cast<int>(line.size());
        if (keep == length || (caret.line == i && caret.column > keep)) continue;
        out.push_back({{{i, keep}, {i, length}}, ""});
    }
    return out;
}

} // namespace guoi::window
