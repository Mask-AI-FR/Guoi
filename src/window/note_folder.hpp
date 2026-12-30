// The folder where one running window keeps its unsaved texts. Everything
// here reads or writes the disk: helper threads only.
#pragma once

#include "text/encoding.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::window {

// One text as it was, and where it belongs.
struct Note {
    std::string path;  // empty for a new text
    std::string title; // of a new text
    text::Text text;
    text::Format format;
    std::uint64_t stamp = 0; // of the file it was made from
};
// One line about the text, then the text itself: even without Guoi a person
// can open the file and take the words out.
[[nodiscard]] std::string note_to_bytes(const Note& note);
[[nodiscard]] std::optional<Note> note_from_bytes(std::string_view bytes);

class NoteFolder {
public:
    // Nothing when the folder cannot be made.
    [[nodiscard]] static std::unique_ptr<NoteFolder> make(const std::filesystem::path& above);
    // Folders of windows that are gone. A lock tells: it ends with the program,
    // however that ends. They are locked now, so that two new windows never
    // offer the same text.
    [[nodiscard]] static std::vector<std::unique_ptr<NoteFolder>> left_behind(const std::filesystem::path& above);
    ~NoteFolder();
    NoteFolder(const NoteFolder&) = delete;
    NoteFolder& operator=(const NoteFolder&) = delete;

    [[nodiscard]] bool write(int number, const Note& note) const;
    void remove(int number) const;
    // A file that cannot be read, or makes no sense, is left out here.
    [[nodiscard]] std::vector<Note> read();
    // Takes away what read() gave. What it left out stays where it is: a person
    // may still find their words in it.
    void remove_read();
    void remove_all() const;

private:
    NoteFolder(std::filesystem::path path, int lock) : m_path(std::move(path)), m_lock(lock) {}
    std::filesystem::path m_path;
    std::vector<std::filesystem::path> m_read;
    int m_lock;
};

} // namespace guoi::window
