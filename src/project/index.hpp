// Every file of the open folder, without what .gitignore hides. Kept up to
// date while files come and go.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::project {

struct Entry {
    std::string name;
    std::string path; // full
    bool folder = false;
    bool ignored = false; // hidden by .gitignore; shown fainter
    bool link = false;    // leads to a place somewhere else
    bool special = false; // neither a file nor a folder: a pipe, or a link to nothing

    friend bool operator==(const Entry&, const Entry&) = default;
};

class Index {
public:
    // `changed` runs on the window thread after files came, went or changed.
    // It gets the changed paths, or nothing when anything may have changed.
    // After folder() read a folder, it gets the path of that folder. Paths in
    // ".git" say that a commit, a switch to another branch or the like happened.
    Index(std::string root, std::function<void(const std::vector<std::string>&)> changed);
    ~Index();
    Index(const Index&) = delete;
    Index& operator=(const Index&) = delete;

    [[nodiscard]] const std::string& root() const;
    // One folder, folders first, then by name. Empty until it was read; `changed`
    // then runs. Reading a folder also watches it.
    [[nodiscard]] const std::vector<Entry>& folder(const std::string& path);
    // The same, for keeping: it stays as it is when the folder changes.
    [[nodiscard]] std::shared_ptr<const std::vector<Entry>> listing(const std::string& path);
    // False while folder() has nothing to show yet.
    [[nodiscard]] bool ready(const std::string& path) const;
    // Why a folder could not be read, in words for the screen. Mostly empty.
    [[nodiscard]] std::string trouble(const std::string& path) const;
    // Goes up when folder() may give something else than before.
    [[nodiscard]] std::uint64_t version() const;

    struct Found {
        std::string path;        // full
        std::string shown;       // from the root
        std::vector<int> places; // bytes of `shown` that match
        int score = 0;
    };
    // The best files for a few typed letters, best first. Answers on the window
    // thread, and a second time when not every folder was read yet. Only the
    // newest question gets an answer. No letters: the files opened last. A path
    // may also be the full one.
    void find(const std::string& typed, int most, std::function<void(std::vector<Found>)> answer);
    // All files. Slow in a big project: helper threads only.
    [[nodiscard]] std::shared_ptr<const std::vector<std::string>> files() const;
    // The same, made on a helper thread and handed over on the window thread.
    void list_files(std::function<void(std::shared_ptr<const std::vector<std::string>>)> then) const;
    // Tells one more part what changed on disk, in the same way as `changed`, but
    // not which folders were read. After a new folder or other rules it comes
    // again, with nothing, as soon as files() knows them.
    void also_tell(std::function<void(const std::vector<std::string>&)> listener);
    // Runs `then` on the window thread once every folder was read; now, if so.
    void when_complete(std::function<void()> then);

    // The person opened this file: find() puts it a little higher from now on.
    void opened(const std::string& path);
    // The app itself made, moved or deleted these. Shows it without waiting for
    // the system to tell.
    void touched(const std::vector<std::string>& paths);
    // The person is back at the window. Reads again what could not be watched.
    void refresh();

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::project
