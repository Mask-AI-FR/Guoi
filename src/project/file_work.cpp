#include "project/file_work.hpp"

#include "project/listing.hpp"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <system_error>

namespace guoi::project {

namespace fs = std::filesystem;
using platform::Done;
using platform::Result;

namespace {

constexpr const char* kAlreadyThere = "This name is already taken";
constexpr std::size_t kLongestName = 255; // bytes, on every usual disk

Result<Done> failed(int code) {
    if (code == EEXIST || code == ENOTEMPTY) return Result<Done>::failed(kAlreadyThere);
    if (code == EACCES || code == EPERM) return Result<Done>::failed("You are not allowed to change this folder");
    if (code == EROFS) return Result<Done>::failed("This disk can only be read");
    if (code == ENOSPC || code == EDQUOT) return Result<Done>::failed("The disk is full");
    if (code == ENOENT) return Result<Done>::failed("It is no longer there");
    if (code == EXDEV) return Result<Done>::failed("The two folders are on different disks. Copy it in a terminal instead");
    return Result<Done>::failed("That did not work: " + std::system_category().message(code));
}

Result<Done> make_folders_above(const std::string& path) {
    std::error_code error;
    fs::create_directories(parent_of(path), error);
    if (!error) return Done{};
    // A file sits where a folder would have to be.
    if (error == std::errc::not_a_directory || error == std::errc::file_exists) {
        return Result<Done>::failed("There is a file where the folder would be");
    }
    return failed(error.value());
}

// Two names of one thing: on some disks "Readme" and "README" are the same.
bool same_thing(const std::string& a, const std::string& b) {
    struct stat first {}, second {};
    return ::lstat(a.c_str(), &first) == 0 && ::lstat(b.c_str(), &second) == 0 && first.st_dev == second.st_dev &&
           first.st_ino == second.st_ino && S_ISDIR(first.st_mode) == S_ISDIR(second.st_mode);
}

// For disks (over a network, mostly) that can not check and move in one step.
// Looking first leaves a very short moment in which another program could make
// that file; without this nothing could be moved there at all.
Result<Done> look_then_move(const std::string& from, const std::string& to) {
    struct stat there {};
    if (::lstat(to.c_str(), &there) == 0) return failed(EEXIST);
    if (::rename(from.c_str(), to.c_str()) != 0) return failed(errno);
    return Done{};
}

} // namespace

Result<Done> make_file(const std::string& path) {
    if (auto above = make_folders_above(path); !above) return above;
    const int file = ::open(path.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0666);
    if (file < 0) return failed(errno);
    ::close(file);
    return Done{};
}

Result<Done> make_folder(const std::string& path) {
    if (auto above = make_folders_above(path); !above) return above;
    if (::mkdir(path.c_str(), 0777) != 0) return failed(errno);
    return Done{};
}

Result<Done> move_file(const std::string& from, const std::string& to) {
    if (from == to) return Done{};
    if (is_inside(to, from)) return Result<Done>::failed("A folder cannot go into itself");
    if (auto above = make_folders_above(to); !above) return above;
    if (::renameat2(AT_FDCWD, from.c_str(), AT_FDCWD, to.c_str(), RENAME_NOREPLACE) == 0) return Done{};
    const int code = errno;
    const bool only_letters = code == EEXIST && parent_of(from) == parent_of(to) && same_thing(from, to);
    if (only_letters && ::rename(from.c_str(), to.c_str()) == 0) return Done{};
    return code == EINVAL || code == ENOSYS ? look_then_move(from, to) : failed(code);
}

std::string trouble_with_name(std::string_view name, bool folders) {
    if (name.empty()) return "Type a name";
    if (!folders && name.find('/') != std::string_view::npos) return "A name cannot have a / in it";
    if (name.starts_with('/')) return "Start with a name, not with a /";
    while (!name.empty()) {
        const std::string_view part = name.substr(0, name.find('/'));
        if (part.empty()) return "Two / in a row do not work";
        if (part == "." || part == "..") return "\"" + std::string(part) + "\" cannot be used as a name";
        if (part.size() > kLongestName) return "This name is too long";
        name.remove_prefix(part.size());
        if (!name.empty()) name.remove_prefix(1);
    }
    return {};
}

} // namespace guoi::project
