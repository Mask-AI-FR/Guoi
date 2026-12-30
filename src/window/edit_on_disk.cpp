#include "window/edit_on_disk.hpp"

#include "platform/files.hpp"
#include "text/encoding.hpp"

#include <algorithm>
#include <filesystem>
#include <utility>

namespace guoi::window {

namespace {

bool edit_one(const lsp::FileEdit& edit) {
    const platform::Result<std::string> bytes = platform::read_file(edit.path);
    if (!bytes) return false;
    text::Loaded loaded = text::from_bytes(*bytes);
    if (loaded.binary) return false;
    auto edits = edit.edits;
    // From the end to the start, so the places before stay right.
    std::ranges::stable_sort(edits, [](const auto& a, const auto& b) { return a.first.start > b.first.start; });
    for (const auto& [range, words] : edits) {
        const std::size_t from = loaded.text.offset(range.start);
        const std::size_t to = loaded.text.offset(range.end);
        if (to < from) return false;
        loaded.text = loaded.text.replace(from, to - from, words);
    }
    int lost = 0;
    const std::string out = text::to_bytes(loaded.text, loaded.format, &lost);
    return lost == 0 && platform::write_file(edit.path, out);
}

} // namespace

EditedFiles edit_on_disk(const std::vector<lsp::FileEdit>& edits) {
    EditedFiles out;
    for (const lsp::FileEdit& edit : edits) {
        if (edit_one(edit)) ++out.changed;
        else out.failed.push_back(std::filesystem::path(edit.path).filename().string());
    }
    return out;
}

} // namespace guoi::window
