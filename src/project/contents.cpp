#include "project/contents.hpp"

#include "platform/files.hpp"

#include <utility>

namespace guoi::project {

namespace {

// Most files are the same on disk and on screen, and need no copy.
bool same_on_screen(const std::string& bytes) {
    return bytes.find('\r') == std::string::npos && bytes.find('\0') == std::string::npos && !bytes.starts_with("\xEF\xBB\xBF") &&
           text::valid_utf8(bytes);
}

} // namespace

Contents contents_of(std::string bytes) {
    Contents out;
    if (same_on_screen(bytes)) {
        out.kind = Contents::Kind::text;
        out.text = std::move(bytes);
        return out;
    }
    const text::Loaded loaded = text::from_bytes(bytes);
    out.kind = loaded.binary ? Contents::Kind::no_text : Contents::Kind::text;
    out.text = loaded.text.str();
    out.format = loaded.format;
    return out;
}

Contents read_contents(const std::string& path) {
    platform::Result<std::string> bytes = platform::read_file(path, kLargestSearched);
    if (bytes) return contents_of(std::move(*bytes));
    Contents out;
    out.trouble = bytes.reason();
    return out;
}

} // namespace guoi::project
