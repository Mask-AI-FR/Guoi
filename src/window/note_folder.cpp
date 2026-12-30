#include "window/note_folder.hpp"

#include "json/json.hpp"
#include "platform/files.hpp"

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

#include <charconv>
#include <system_error>

namespace guoi::window {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kEnding = ".txt";

// Opens the lock file and takes the lock. -1 when somebody else has it.
int take_lock(const fs::path& folder, bool make) {
    // Closed in the programs we start: a server that outlives a crash must not
    // make the notes look as if somebody still used them.
    const int file = ::open((folder / "lock").c_str(), O_RDWR | O_CLOEXEC | (make ? O_CREAT : 0), 0600);
    if (file < 0) return -1;
    if (::flock(file, LOCK_EX | LOCK_NB) == 0) return file;
    ::close(file);
    return -1;
}

// Yes when nobody can tell: such a folder is not thrown away.
bool may_have_notes(const fs::path& folder) {
    std::error_code error;
    for (fs::directory_iterator at(folder, error), end; !error && at != end; at.increment(error)) {
        if (at->path().extension() == kEnding) return true;
    }
    return static_cast<bool>(error);
}

std::uint64_t number_of(const std::string& digits) {
    std::uint64_t out = 0;
    std::from_chars(digits.data(), digits.data() + digits.size(), out);
    return out;
}

} // namespace

std::string note_to_bytes(const Note& note) {
    const json::Value about = json::Value::object({{"path", note.path},
                                                   {"title", note.title},
                                                   {"encoding", static_cast<int>(note.format.encoding)},
                                                   {"crlf", note.format.line_ending == text::LineEnding::crlf},
                                                   // Too big for a JSON number.
                                                   {"stamp", std::to_string(note.stamp)}});
    return json::dump(about) + "\n" + note.text.str();
}

std::optional<Note> note_from_bytes(std::string_view bytes) {
    const std::size_t end = bytes.find('\n');
    if (end == std::string_view::npos) return std::nullopt;
    const std::optional<json::Value> about = json::parse(bytes.substr(0, end));
    if (!about || !about->is_object()) return std::nullopt;
    Note note;
    note.path = (*about)["path"].as_string();
    note.title = (*about)["title"].as_string();
    const auto encoding = (*about)["encoding"].as_int();
    if (encoding >= 0 && encoding <= static_cast<int>(text::Encoding::windows_1252)) note.format.encoding = static_cast<text::Encoding>(encoding);
    note.format.line_ending = (*about)["crlf"].as_bool() ? text::LineEnding::crlf : text::LineEnding::lf;
    note.stamp = number_of((*about)["stamp"].as_string());
    const std::string_view words = bytes.substr(end + 1);
    note.text = text::valid_utf8(words) ? text::Text(words) : text::from_bytes(words).text;
    return note;
}

std::unique_ptr<NoteFolder> NoteFolder::make(const fs::path& above) {
    std::error_code error;
    fs::create_directories(above, error);
    // Unsaved words can be private, so nobody else on this computer reads them.
    fs::permissions(above, fs::perms::owner_all, error);
    for (int attempt = 0; attempt < 20; ++attempt) {
        const fs::path folder = above / (std::to_string(::getpid()) + "-" + std::to_string(attempt));
        if (::mkdir(folder.c_str(), 0700) != 0) continue;
        const int lock = take_lock(folder, true);
        if (lock < 0) continue;
        auto out = std::unique_ptr<NoteFolder>(new NoteFolder(folder, lock));
        // Another window that starts just now may have taken it for an old, empty one.
        if (fs::exists(folder / "lock", error)) return out;
    }
    return nullptr;
}

std::vector<std::unique_ptr<NoteFolder>> NoteFolder::left_behind(const fs::path& above) {
    std::vector<std::unique_ptr<NoteFolder>> out;
    std::error_code error;
    for (const fs::directory_entry& entry : platform::entries_in(above)) {
        if (!entry.is_directory(error)) continue;
        const int lock = take_lock(entry.path(), false);
        if (lock < 0) continue;
        auto folder = std::unique_ptr<NoteFolder>(new NoteFolder(entry.path(), lock));
        if (may_have_notes(entry.path())) out.push_back(std::move(folder));
        else folder->remove_all();
    }
    return out;
}

NoteFolder::~NoteFolder() { ::close(m_lock); }

bool NoteFolder::write(int number, const Note& note) const {
    return static_cast<bool>(platform::write_file(m_path / (std::to_string(number) + std::string(kEnding)), note_to_bytes(note)));
}

void NoteFolder::remove(int number) const {
    std::error_code error;
    fs::remove(m_path / (std::to_string(number) + std::string(kEnding)), error);
}

std::vector<Note> NoteFolder::read() {
    std::vector<Note> out;
    m_read.clear();
    for (const fs::directory_entry& entry : platform::entries_in(m_path)) {
        if (entry.path().extension() != kEnding) continue;
        const platform::Result<std::string> bytes = platform::read_file(entry.path());
        std::optional<Note> note = bytes ? note_from_bytes(*bytes) : std::nullopt;
        if (!note) continue;
        out.push_back(std::move(*note));
        m_read.push_back(entry.path());
    }
    return out;
}

void NoteFolder::remove_read() {
    std::error_code error; // what stays is offered again the next time
    for (const fs::path& note : std::exchange(m_read, {})) fs::remove(note, error);
    if (!may_have_notes(m_path)) remove_all();
}

void NoteFolder::remove_all() const {
    std::error_code error;
    fs::remove_all(m_path, error);
}

} // namespace guoi::window
