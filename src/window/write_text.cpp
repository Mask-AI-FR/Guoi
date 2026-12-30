#include "window/write_text.hpp"

#include "platform/files.hpp"

#include <optional>

namespace guoi::window {

namespace {

bool says(const std::string& path, const std::string& bytes) {
    const platform::Result<std::string> there = platform::read_file(path);
    return there && *there == bytes;
}

} // namespace

Written write_text(const WriteJob& job) {
    Written out;
    const std::string bytes = text::to_bytes(job.text, job.format, &out.lost);
    if (out.lost > 0 && !job.lose_signs) {
        out.outcome = Written::Outcome::signs_missing;
        out.reason = "Its encoding has no place for some characters";
        return out;
    }
    const std::uint64_t before = platform::stamp(job.path);
    // Touched, or changed there and back: nobody loses anything then.
    const bool changed = !job.over_changes && before != 0 && before != job.stamp && !says(job.path, bytes);
    const std::optional<std::uint64_t> known = job.over_changes ? std::nullopt : std::optional(before);
    const platform::Result<std::uint64_t> written = changed ? platform::Result<std::uint64_t>(0) : platform::replace_file(job.path, bytes, known);
    if (!written) {
        out.reason = written.reason();
        return out;
    }
    if (*written == 0) {
        out.outcome = Written::Outcome::changed_on_disk;
        out.reason = "Another program changed it";
        return out;
    }
    out.outcome = Written::Outcome::done;
    out.stamp = *written;
    // Some disks of other computers set the time when a file is closed. With other
    // words in it, another program was quick, and the next look has to find that.
    const std::uint64_t now = platform::stamp(job.path);
    if (now != out.stamp && says(job.path, bytes)) out.stamp = now;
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
