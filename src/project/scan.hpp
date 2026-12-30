// Reads a folder and everything below it that is not hidden, on helper
// threads, in short turns so that other work gets its share.
#pragma once

#include "project/listing.hpp"

#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace guoi::project {

class Scan : public std::enable_shared_from_this<Scan> {
public:
    // Reads one folder. Runs on helper threads, several at once.
    using Read = std::function<Listing(const std::string& path, const RulesPtr& above)>;
    // `root` is the project. Links that lead back into it are not followed.
    Scan(std::string root, Read read) : m_root(std::move(root)), m_read(std::move(read)) {}

    // `above` are the rules of the folder this one is in. `after` runs on a
    // helper thread once nothing is left to read.
    void add(std::string path, RulesPtr above, std::function<void()> after = {});
    void stop();

private:
    struct Waiting {
        std::string path;
        RulesPtr above;
    };
    void start_workers();
    void work();
    [[nodiscard]] std::optional<Waiting> take();
    void read(const Waiting& next);
    [[nodiscard]] bool worth_reading(const Entry& entry);
    [[nodiscard]] bool worth_following(const std::string& link);

    const std::string m_root;
    const Read m_read;
    std::mutex m_mutex; // for all below
    std::deque<Waiting> m_waiting;
    std::vector<std::function<void()>> m_after;
    std::unordered_map<std::string, std::string> m_followed; // links, and where they lead
    int m_working = 0;
    bool m_stopped = false;
};

} // namespace guoi::project
