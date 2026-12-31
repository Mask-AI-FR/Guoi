#include "platform/files.hpp"

#include "platform/unfinished.hpp"

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <cstring>
#include <ctime>
#include <system_error>

namespace guoi::platform {

namespace {

constexpr const char* kMayNotRead = "You are not allowed to read this file";
constexpr const char* kMayNotChange = "You are not allowed to change this file";
constexpr const char* kMayNotAdd = "You are not allowed to change this folder";

// What the system says is for programmers, so what happens to people has words
// of its own. The rest hardly ever happens and stays as the system says it.
std::string reason_of(int code, const char* refused = "The system does not allow it") {
    switch (code) {
    case EACCES:
    case EPERM: return refused;
    case ENOENT: return "It is no longer there";
    case ENOSPC:
    case EDQUOT: return "The disk is full";
    case EROFS: return "This disk can only be read";
    default: return std::system_category().message(code);
    }
}

class FileHandle {
public:
    explicit FileHandle(int handle) : m_handle(handle) {}
    ~FileHandle() {
        if (m_handle >= 0) ::close(m_handle);
    }
    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;
    [[nodiscard]] int get() const { return m_handle; }

private:
    int m_handle;
};

bool write_all(int handle, std::string_view bytes) {
    while (!bytes.empty()) {
        const ssize_t written = ::write(handle, bytes.data(), bytes.size());
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) return false;
        bytes.remove_prefix(static_cast<std::size_t>(written));
    }
    return true;
}

std::uint64_t stamp_of(const struct stat& info) {
    std::uint64_t value = static_cast<std::uint64_t>(info.st_mtim.tv_sec) * 1000000007ull;
    value ^= static_cast<std::uint64_t>(info.st_mtim.tv_nsec) * 31;
    value ^= static_cast<std::uint64_t>(info.st_size) << 32 ^ static_cast<std::uint64_t>(info.st_ino);
    return value == 0 ? 1 : value;
}

// The plain way, for files that must stay the same file on disk. Takes the room
// before it changes anything, as far as the disk can promise it (Btrfs can not):
// a disk that is full in the middle of it leaves half a file. Gives its stamp from
// before the slow part: who writes to the file during that is somebody else.
Result<std::uint64_t> write_over(const fs::path& target, std::string_view bytes) {
    using Out = Result<std::uint64_t>;
    const FileHandle file(::open(target.c_str(), O_WRONLY | O_CLOEXEC));
    if (file.get() < 0) return Out::failed(reason_of(errno, kMayNotChange));
    const auto size = static_cast<off_t>(bytes.size());
    const bool full = ::fallocate(file.get(), FALLOC_FL_KEEP_SIZE, 0, size) != 0 && (errno == ENOSPC || errno == EDQUOT);
    struct stat info {};
    if (full || !write_all(file.get(), bytes) || ::ftruncate(file.get(), size) != 0 || ::fstat(file.get(), &info) != 0 || ::fsync(file.get()) != 0) {
        return Out::failed(reason_of(errno));
    }
    return stamp_of(info);
}

// Rights for single people, and notes other programs put on a file. What the
// system itself puts on every file (SELinux) comes back by itself.
bool has_extras(const fs::path& path) {
    std::array<char, 4096> names{};
    const ssize_t size = ::listxattr(path.c_str(), names.data(), names.size());
    if (size < 0) return errno == ERANGE; // more of them than fit
    std::string_view rest(names.data(), static_cast<std::size_t>(size));
    while (!rest.empty()) {
        const std::string_view name = rest.substr(0, rest.find('\0'));
        if (name.starts_with("user.") || name == "system.posix_acl_access") return true;
        rest.remove_prefix(std::min(name.size() + 1, rest.size()));
    }
    return false;
}

// The address form the trash uses: everything but plain characters as %XX.
std::string percent(const std::string& path) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    std::string out;
    for (const char c : path) {
        const auto byte = static_cast<unsigned char>(c);
        if (std::isalnum(byte) || std::strchr("/-_.~", c)) {
            out.push_back(c);
        } else {
            out.push_back('%');
            out.push_back(kDigits[byte >> 4]);
            out.push_back(kDigits[byte & 0xF]);
        }
    }
    return out;
}

// A name has room for 255 bytes, and what is put behind it needs some of them.
// It is cut in front of a letter: some disks take only whole ones.
std::string with_room(const std::string& name) {
    std::size_t end = 200;
    if (name.size() <= end) return name;
    while (end > 0 && (static_cast<unsigned char>(name[end]) & 0xC0) == 0x80) --end;
    return name.substr(0, end);
}

constexpr const char* kNoTrashHere = "This disk has no trash, so nothing was deleted";

struct Trash {
    fs::path folder;
    fs::path top; // of another disk: its notes tell the way from here. Empty for the one at home
};

Trash trash_at_home() { return {data_folder().parent_path() / "Trash", {}}; }

// A file can only be moved within its disk, so every other disk has a trash at
// its top. File managers look for it there too.
Trash trash_of_disk(const fs::path& path) {
    std::error_code error;
    fs::path top = fs::canonical(fs::absolute(path, error).parent_path(), error);
    struct stat here {}, above {};
    if (error || ::stat(top.c_str(), &here) != 0) return {};
    while (top.has_relative_path() && ::stat(top.parent_path().c_str(), &above) == 0 && above.st_dev == here.st_dev) top = top.parent_path();
    return {top / (".Trash-" + std::to_string(::getuid())), top};
}

bool make_trash(const Trash& trash) {
    if (trash.folder.empty()) return (errno = ENOENT, false);
    std::error_code error;
    fs::create_directories(trash.folder.parent_path(), error);
    ::mkdir(trash.folder.c_str(), 0700); // only for the person who throws away
    struct stat info {};
    if (!trash.top.empty() && ::lstat(trash.folder.c_str(), &info) != 0) return false;
    // Fails closed: on a shared disk somebody else could have put a link there, to get the files.
    if (!trash.top.empty() && (!S_ISDIR(info.st_mode) || info.st_uid != ::getuid())) return (errno = EACCES, false);
    for (const char* part : {"files", "info"}) {
        if (::mkdir((trash.folder / part).c_str(), 0700) != 0 && errno != EEXIST) return false;
    }
    return true;
}

struct TrashPlace {
    fs::path source;
    fs::path file; // a free name in the trash
    fs::path note; // where the file was and when it left; already written
};

std::string trash_note(const fs::path& where) {
    std::array<char, 32> date{};
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    ::localtime_r(&now, &local);
    std::strftime(date.data(), date.size(), "%Y-%m-%dT%H:%M:%S", &local);
    return "[Trash Info]\nPath=" + percent(where.string()) + "\nDeletionDate=" + date.data() + "\n";
}

Result<TrashPlace> place_in_trash(const fs::path& path, const Trash& trash) {
    using Out = Result<TrashPlace>;
    std::error_code error;
    const fs::path source = fs::absolute(path, error).lexically_normal();
    if (error || !fs::exists(fs::symlink_status(source, error))) return Out::failed("This file no longer exists");
    if (!make_trash(trash)) return Out::failed(trash.top.empty() ? "The trash folder cannot be used: " + reason_of(errno) : kNoTrashHere);
    const fs::path from_top = trash.top.empty() ? source : (fs::canonical(source.parent_path(), error) / source.filename()).lexically_relative(trash.top);

    const fs::path called = with_room(source.filename().string());
    std::string name = called.string();
    for (int number = 2;; ++number) {
        const TrashPlace place{source, trash.folder / "files" / name, trash.folder / "info" / (name + ".trashinfo")};
        name = called.stem().string() + "." + std::to_string(number) + called.extension().string();
        if (fs::exists(fs::symlink_status(place.file, error))) continue;
        // Making the note takes the name: two threads can not both get it.
        const FileHandle note(::open(place.note.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600));
        if (note.get() < 0 && errno == EEXIST) continue;
        if (note.get() < 0 || !write_all(note.get(), trash_note(from_top))) return Out::failed("The trash folder cannot be used: " + reason_of(errno));
        return place;
    }
}

// `said`: how long the file says it is. Files in /proc and files still being
// written are longer than that.
Result<std::string> read_to_end(const FileHandle& file, std::size_t said, std::uintmax_t largest) {
    using Out = Result<std::string>;
    // One byte more than it says: the end of the file then shows without more memory.
    std::string bytes(said + 1, '\0');
    std::size_t filled = 0;
    while (true) {
        if (filled == bytes.size()) bytes.resize(bytes.size() + 65536);
        const ssize_t got = ::read(file.get(), bytes.data() + filled, bytes.size() - filled);
        if (got < 0 && errno == EINTR) continue;
        if (got < 0) return Out::failed(reason_of(errno));
        if (got == 0) break;
        filled += static_cast<std::size_t>(got);
        if (filled > largest) return Out::failed("This file is too big to open");
    }
    bytes.resize(filled);
    return bytes;
}

// With the folders above it that are missing.
void make_private_folder(const fs::path& path) {
    if (path.empty() || ::mkdir(path.c_str(), 0700) == 0 || errno != ENOENT) return;
    make_private_folder(path.parent_path());
    ::mkdir(path.c_str(), 0700);
}

// The file before it is written. Behind a link it is the one the link points to.
struct OldFile {
    fs::path path;
    struct stat info {};
    bool exists = false;
    bool stays = false; // a new file in its place would lose something
};

Result<OldFile> old_file(const fs::path& path) {
    using Out = Result<OldFile>;
    std::error_code error;
    OldFile out;
    out.path = path;
    if (fs::is_symlink(fs::symlink_status(path, error))) {
        out.path = fs::canonical(path, error);
        if (error) return Out::failed("This link points to a file that does not exist");
    }
    out.exists = ::stat(out.path.c_str(), &out.info) == 0;
    if (!out.exists) return out;
    if (::access(out.path.c_str(), W_OK) != 0) return Out::failed(reason_of(errno, kMayNotChange));
    // A new file would lose another owner and extras, and split a file with several names.
    out.stays = out.info.st_uid != ::geteuid() || out.info.st_nlink > 1 || has_extras(out.path);
    return out;
}

// In the same folder, because only there one step puts it in place of the file.
std::string name_beside(const fs::path& file) {
    static std::atomic<unsigned> counter = 0;
    const std::string ending = ".guoi-" + std::to_string(::getpid()) + "-" + std::to_string(++counter);
    return (file.parent_path() / (with_room(file.filename().string()) + ending)).string();
}

// Gives the new file the group and the rights of the old one. False when they
// are not the same then.
bool takes_rights_of(const OldFile& old, const FileHandle& file, const std::string& name) {
    return !has_extras(name) && ::fchown(file.get(), static_cast<uid_t>(-1), old.info.st_gid) == 0 && ::fchmod(file.get(), old.info.st_mode & 07777) == 0;
}

// `rights` are for a file that is not there yet; the folder is. The order of the
// steps is what makes a save safe: the old file stays as it is until all of the
// new text is on the disk beside it. Only where nothing may be put beside it, it
// is written over at once. `known` and what comes back: see replace_file().
Result<std::uint64_t> write(const fs::path& path, std::string_view bytes, mode_t rights, std::optional<std::uint64_t> known = {}) {
    using Out = Result<std::uint64_t>;
    const auto whole = must_finish(); // also for whoever closes the window in the middle of it
    const Result<OldFile> found = old_file(path);
    if (!found) return Out::failed(found.reason());
    const OldFile& old = *found;
    const std::string name = name_beside(old.path);
    const FileHandle file(::open(name.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, old.exists ? 0600 : rights));
    if (file.get() < 0) return old.exists && errno == EACCES ? write_over(old.path, bytes) : Out::failed(reason_of(errno, kMayNotAdd));
    const auto give_up = [&name](int code) {
        ::unlink(name.c_str());
        return Out::failed(reason_of(code));
    };
    if (!write_all(file.get(), bytes)) return give_up(errno);
    // Fails open: who may not give a file to its group, or uses a disk that keeps
    // no rights, still saves. The old file stays then, and is written over. So it is
    // where the folder lets more people into every new file: the old one kept them out.
    const bool same_file = old.stays || (old.exists && !takes_rights_of(old, file, name));
    struct stat info {};
    if (::fsync(file.get()) != 0 || ::fstat(file.get(), &info) != 0) return give_up(errno);
    if (known && stamp(old.path) != *known) {
        ::unlink(name.c_str());
        return std::uint64_t{0};
    }
    if (same_file) {
        // Until all of it is written, the new text is safe in the file beside it.
        const Out over = write_over(old.path, bytes);
        if (!over) return Out::failed(over.reason() + ". The whole text is in " + fs::path(name).filename().string());
        ::unlink(name.c_str());
        return over;
    }
    if (::rename(name.c_str(), old.path.c_str()) != 0) return give_up(errno);
    return stamp_of(info);
}

Result<Done> without_stamp(const Result<std::uint64_t>& written) { return written ? Result<Done>(Done{}) : Result<Done>::failed(written.reason()); }

void make_folder_for(const fs::path& file) {
    std::error_code error; // then the file says why it cannot be written
    if (file.has_parent_path()) fs::create_directories(file.parent_path(), error);
}

} // namespace

Result<std::string> read_file(const fs::path& path, std::uintmax_t largest) {
    using Out = Result<std::string>;
    // O_NONBLOCK: opening a named pipe would otherwise wait for ever.
    const FileHandle file(::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK));
    if (file.get() < 0) return Out::failed(reason_of(errno, kMayNotRead));
    struct stat info {};
    if (::fstat(file.get(), &info) != 0) return Out::failed(reason_of(errno));
    if (S_ISDIR(info.st_mode)) return Out::failed("This is a folder");
    if (!S_ISREG(info.st_mode)) return Out::failed("This is not a normal file");
    if (static_cast<std::uintmax_t>(info.st_size) > largest) return Out::failed("This file is too big to open");
    return read_to_end(file, static_cast<std::size_t>(info.st_size), largest);
}

Result<std::string> read_start(const fs::path& path, std::size_t most) {
    using Out = Result<std::string>;
    const FileHandle file(::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK));
    if (file.get() < 0) return Out::failed(reason_of(errno, kMayNotRead));
    std::string bytes(most, '\0');
    ssize_t got = 0;
    do got = ::pread(file.get(), bytes.data(), most, 0);
    while (got < 0 && errno == EINTR);
    if (got < 0) return Out::failed(reason_of(errno));
    bytes.resize(static_cast<std::size_t>(got));
    return bytes;
}

Result<Done> write_file(const fs::path& path, std::string_view bytes) {
    make_folder_for(path);
    return without_stamp(write(path, bytes, 0666));
}

Result<std::uint64_t> replace_file(const fs::path& path, std::string_view bytes, std::optional<std::uint64_t> known) {
    // Where nothing may be put beside it, this is the only look: it is written over at once.
    if (known && stamp(path) != *known) return std::uint64_t{0};
    make_folder_for(path);
    return write(path, bytes, 0666, known);
}

Result<Done> write_private_file(const fs::path& path, std::string_view bytes) {
    make_private_folder(path.parent_path());
    return without_stamp(write(path, bytes, 0600));
}

std::vector<fs::directory_entry> entries_in(const fs::path& folder) {
    std::vector<fs::directory_entry> out;
    std::error_code error;
    // A plain `for (entry : directory_iterator)` throws when the disk goes away in
    // the middle, and in a helper thread that would end the app.
    for (fs::directory_iterator at(folder, error), end; !error && at != end; at.increment(error)) out.push_back(*at);
    return out;
}

std::uint64_t stamp(const fs::path& path) {
    struct stat info {};
    return ::stat(path.c_str(), &info) == 0 ? stamp_of(info) : 0;
}

Result<Done> move_to_trash(const fs::path& path) {
    for (const Trash& trash : {trash_at_home(), trash_of_disk(path)}) {
        const auto place = place_in_trash(path, trash);
        if (!place) return Result<Done>::failed(place.reason());
        std::error_code error, ignored;
        fs::rename(place->source, place->file, error);
        if (!error) return Done{};
        fs::remove(place->note, ignored);
        if (error != std::errc::cross_device_link) return Result<Done>::failed(error.message());
    }
    // Fails closed: the file stays where it is. Copying it to the trash at home
    // and deleting it here could lose it half way.
    return Result<Done>::failed(kNoTrashHere);
}

Result<Done> copy_to_trash(const fs::path& path) {
    const auto place = place_in_trash(path, trash_at_home());
    if (!place) return Result<Done>::failed(place.reason());
    std::error_code error;
    if (fs::is_symlink(fs::symlink_status(place->source, error))) fs::copy_symlink(place->source, place->file, error);
    else fs::copy_file(place->source, place->file, error);
    if (!error) return Done{};
    std::error_code ignored;
    fs::remove(place->file, ignored);
    fs::remove(place->note, ignored);
    return Result<Done>::failed("No copy could be put into the trash: " + error.message());
}

} // namespace guoi::platform
