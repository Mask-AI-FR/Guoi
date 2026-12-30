// One search through many files, on a few helper threads.
#pragma once

#include "platform/tasks.hpp"
#include "project/only_in.hpp"
#include "project/results.hpp"
#include "text/text.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace guoi::project {

class SearchRun : public std::enable_shared_from_this<SearchRun> {
public:
    // More than anybody reads, and all of them stay in memory.
    static constexpr std::size_t kMostHits = 50'000;

    struct Job {
        text::SearchFor wanted;
        std::string root;
        std::shared_ptr<const std::vector<std::string>> files; // full paths
        std::map<std::string, text::Text> open;                // changed in the window: searched as they are there
        OnlyIn only_in;
        std::unordered_map<std::string, Left> left = {}; // by the full path
    };
    enum class End { all_done, too_many, too_hard, bad_pattern };
    struct News {
        std::vector<FileHits> files; // found since the last time
        float part = 0;              // of all files, 0 to 1
        bool over = false;
        // Only when it is over:
        End end = End::all_done;
        std::string trouble;               // what is wrong with the pattern
        std::vector<std::string> left_out; // too big, although they hold text
        std::vector<std::string> given_up; // the pattern takes too long in them
    };
    // `tell` runs on the window thread, several times a second at most.
    static std::shared_ptr<SearchRun> start(Job job, std::function<void(News)> tell);
    // Nothing is told any more. Window thread.
    void stop();

private:
    SearchRun(Job job, std::function<void(News)> tell);
    void begin();
    // What one thread does. It gives the thread back now and then, so that a
    // long search never keeps other work waiting.
    void work(const std::shared_ptr<text::Matcher>& matcher);
    [[nodiscard]] bool look_at_next(text::Matcher& matcher);
    void look_into(std::size_t place, bool big, text::Matcher& matcher);
    // Both false when the file can be searched right now.
    [[nodiscard]] bool put_off(std::size_t place);
    [[nodiscard]] bool leave_out(std::size_t place);
    void search(std::size_t place, std::string_view text, text::Matcher& matcher);
    [[nodiscard]] text::Matcher::End collect(std::string_view text, text::Matcher& matcher, std::vector<Hit>& hits);
    void finish(End end, const std::string& trouble = {});
    void tell_soon();
    void hand_over(); // window thread

    const Job m_job;
    std::function<void(News)> m_tell; // window thread
    std::atomic<bool> m_stopped = false;
    std::atomic<std::size_t> m_next = 0;
    std::atomic<std::size_t> m_looked_at = 0;
    std::atomic<std::size_t> m_hits = 0;
    std::atomic<int> m_hard_files = 0;
    std::atomic<int> m_working = 0;
    std::atomic<bool> m_news_on_its_way = false;

    std::mutex m_mutex; // for the rest
    std::vector<std::pair<std::uintmax_t, std::size_t>> m_big; // size and place; they come last
    News m_news;
};

} // namespace guoi::project
