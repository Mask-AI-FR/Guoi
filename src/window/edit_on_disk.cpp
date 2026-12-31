#include "window/edit_on_disk.hpp"

#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "platform/unfinished.hpp"
#include "text/encoding.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <tuple>
#include <utility>

namespace guoi::window {

namespace {

bool edit_one(const lsp::FileEdit& edit) {
    const std::uint64_t stamp = platform::stamp(edit.path); // first: who writes after this is noticed
    const platform::Result<std::string> bytes = platform::read_file(edit.path);
    if (!bytes) return false;
    text::Loaded loaded = text::from_bytes(*bytes);
    if (loaded.binary) return false;
    auto edits = edit.edits;
    // From the end to the start, so the places before stay right. What goes in at
    // one place keeps its order that way, and stands before what is replaced there.
    std::ranges::reverse(edits);
    std::ranges::stable_sort(edits, [](const auto& a, const auto& b) { return std::tie(a.first.start, a.first.end) > std::tie(b.first.start, b.first.end); });
    for (const auto& [range, words] : edits) {
        const std::size_t from = loaded.text.offset(range.start);
        const std::size_t to = loaded.text.offset(range.end);
        if (to < from) return false;
        loaded.text = loaded.text.replace(from, to - from, words);
    }
    int lost = 0;
    const std::string out = text::to_bytes(loaded.text, loaded.format, &lost);
    if (lost > 0) return false;
    const platform::Result<std::uint64_t> written = platform::replace_file(edit.path, out, stamp);
    return written && *written != 0;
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

void edit_in_background(std::vector<lsp::FileEdit> edits, std::function<void(const EditedFiles&)> then) {
    platform::in_background([edits = std::move(edits), whole = platform::must_finish()] { return edit_on_disk(edits); }, std::move(then));
}

} // namespace guoi::window
