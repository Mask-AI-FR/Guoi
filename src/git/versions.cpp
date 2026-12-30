#include "git/git_command.hpp"
#include "git/plain_words.hpp"
#include "git/work.hpp"
#include "platform/files.hpp"
#include "text/encoding.hpp"

#include <charconv>
#include <filesystem>
#include <sys/stat.h>

namespace guoi::git {

namespace {

namespace fs = std::filesystem;

constexpr std::size_t kBiggest = 24u << 20; // bytes; comparing more helps nobody and takes long

// One file as the last commit has it: how it is kept, and its bytes.
struct Side {
    bool there = false;
    bool too_big = false;
    bool runs = false; // may be started as a program
    std::string problem; // why its bytes could not be read
    std::string bytes;
};

// "100644 blob 5626abf...       4\tname"
Side last_commit_side(const std::string& root, const std::string& path) {
    Side out;
    const Reply listed = look(root, {.words = {"ls-tree", "--long", "-z", "HEAD", "--", path}});
    const std::string_view line = std::string_view(listed.output).substr(0, listed.output.find('\t'));
    if (!good(listed) || line.size() < 14) return out;
    out.there = true;
    out.runs = line.starts_with("100755");
    if (line.starts_with("160000")) return out; // a project of its own: there is no text
    const std::string_view after = line.substr(12); // "100644 blob " is as long as "120000 blob "
    const std::string id(after.substr(0, after.find(' ')));
    const std::size_t digits = line.find_last_not_of("0123456789") + 1;
    std::size_t size = 0;
    std::from_chars(line.data() + digits, line.data() + line.size(), size);
    if (size > kBiggest) {
        out.too_big = true;
        return out;
    }
    const Reply content = look(root, {.words = {"cat-file", "blob", id}, .most_output = kBiggest + 65536});
    // Fails closed: showing nothing as the old text would look like a new file.
    if (good(content)) out.bytes = content.output;
    else out.problem = "The text of your last commit could not be read. Git says: " + said(content.errors);
    return out;
}

Side disk_side(const std::string& path) {
    Side out;
    struct stat info {};
    // A folder can stand where a file was: then the file is gone.
    if (::lstat(path.c_str(), &info) != 0 || S_ISDIR(info.st_mode)) return out;
    out.there = true;
    out.runs = (info.st_mode & S_IXUSR) != 0;
    std::error_code error;
    // Git keeps where a link points to, not what is there.
    if (S_ISLNK(info.st_mode)) {
        out.runs = false;
        out.bytes = fs::read_symlink(path, error).string();
        return out;
    }
    out.too_big = static_cast<std::size_t>(info.st_size) > kBiggest;
    if (out.too_big) return out;
    auto bytes = platform::read_file(path, kBiggest);
    if (bytes) out.bytes = std::move(*bytes);
    else out.problem = bytes.reason() + ".";
    return out;
}

// Git LFS commits a short note in place of a big file.
bool is_note_for_big_file(std::string_view bytes) { return bytes.starts_with("version https://git-lfs.github.com/spec/"); }

std::string what_else_changed(const Side& before, const Side& now, const text::Format& old_format, const text::Format& format) {
    if (old_format.line_ending != format.line_ending) return "Only the ends of the lines changed: Windows and Linux mark them differently. The words are the same.";
    if (old_format.encoding != format.encoding) return "Only the way the letters are stored changed, from " + std::string(text::name_of(old_format.encoding)) + " to " + std::string(text::name_of(format.encoding)) + ".";
    if (before.runs != now.runs) return now.runs ? "The words are the same. The file can be run as a program now." : "The words are the same. The file cannot be run as a program any more.";
    return {};
}

// The words of both sides, and what else changed when these are the same.
void read_texts(Versions& out, const Side& before, const Side& now) {
    const text::Loaded old_text = text::from_bytes(before.bytes);
    const text::Loaded text = text::from_bytes(now.bytes);
    out.binary = old_text.binary || text.binary || is_note_for_big_file(before.bytes);
    if (out.binary) return;
    out.before = old_text.text;
    out.now = text.text;
    const bool same = before.there && now.there && out.before.size() == out.now.size() && out.before.str() == out.now.str();
    if (same) out.only = what_else_changed(before, now, old_text.format, text.format);
}

} // namespace

Versions read_versions(const std::string& root, const FileChange* change, const std::string& path) {
    Versions out;
    if (change && change->own_project) return out; // a folder: there is no text on either side
    const std::string old_path = change && !change->from.empty() ? change->from : path;
    const Side before = last_commit_side(root, inside(root, old_path));
    const Side now = disk_side(path);
    out.was_there = before.there;
    out.is_there = now.there;
    out.too_big = before.too_big || now.too_big;
    out.problem = before.problem.empty() ? now.problem : before.problem;
    if (!out.too_big && out.problem.empty()) read_texts(out, before, now);
    return out;
}

} // namespace guoi::git
