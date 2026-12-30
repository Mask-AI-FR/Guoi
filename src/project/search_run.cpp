#include "project/search_run.hpp"

#include "platform/files.hpp"
#include "project/contents.hpp"
#include "project/listing.hpp"
#include "text/encoding.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <utility>

namespace guoi::project {

namespace {

using Clock = std::chrono::steady_clock;

constexpr int kThreads = 3;
constexpr std::size_t kBigFile = 1024 * 1024;
// A smaller file is read as fast as its start alone.
constexpr std::size_t kWorthALook = 64 * 1024;
// One strange file, such as a program squeezed into a single line, must not end
// the whole search. A pattern that is hard in more files than this does.
constexpr int kMostHardFiles = 5;
constexpr auto kTurn = std::chrono::milliseconds(25);
constexpr float kBetweenNews = 0.06f; // seconds

// Pictures, programs and archives are known by their start, so nobody waits
// until all of them is read. What cannot be read has nothing to show either.
bool nothing_to_search(const std::string& path) {
    const auto start = platform::read_start(path, text::kStartOfFile);
    return !start || text::surely_binary(*start);
}

} // namespace

SearchRun::SearchRun(Job job, std::function<void(News)> tell) : m_job(std::move(job)), m_tell(std::move(tell)) {}

std::shared_ptr<SearchRun> SearchRun::start(Job job, std::function<void(News)> tell) {
    std::shared_ptr<SearchRun> run(new SearchRun(std::move(job), std::move(tell)));
    platform::in_background([run] { run->begin(); });
    return run;
}

void SearchRun::stop() {
    m_stopped = true;
    m_tell = nullptr;
}

void SearchRun::begin() {
    std::vector<std::shared_ptr<text::Matcher>> matchers;
    for (int i = 0; i < kThreads; ++i) matchers.push_back(std::make_shared<text::Matcher>(m_job.wanted));
    if (const std::string& trouble = matchers[0]->trouble(); !trouble.empty()) return finish(End::bad_pattern, trouble);
    m_working = kThreads;
    for (const auto& matcher : matchers) {
        platform::in_background([self = shared_from_this(), matcher] { self->work(matcher); });
    }
}

void SearchRun::work(const std::shared_ptr<text::Matcher>& matcher) {
    const auto end = Clock::now() + kTurn;
    while (!m_stopped && look_at_next(*matcher)) {
        if (Clock::now() < end) continue;
        return platform::in_background([self = shared_from_this(), matcher] { self->work(matcher); });
    }
    if (--m_working == 0) finish(End::all_done);
}

// False when no file is left for this thread. A big file found by another
// thread later on is that thread's own.
bool SearchRun::look_at_next(text::Matcher& matcher) {
    const std::vector<std::string>& files = *m_job.files;
    if (const std::size_t place = m_next++; place < files.size()) {
        look_into(place, false, matcher);
        return true;
    }
    std::size_t place = 0;
    {
        const std::lock_guard lock(m_mutex);
        const auto smallest = std::ranges::min_element(m_big);
        if (smallest == m_big.end()) return false;
        place = smallest->second;
        m_big.erase(smallest);
    }
    look_into(place, true, matcher);
    return true;
}

void SearchRun::look_into(std::size_t place, bool big, text::Matcher& matcher) {
    const std::string& path = (*m_job.files)[place];
    if (!m_job.only_in.takes(from_root(path, m_job.root))) {
        ++m_looked_at;
        return;
    }
    if (const auto open = m_job.open.find(path); open != m_job.open.end()) {
        search(place, open->second.str(), matcher);
        return;
    }
    if (big ? leave_out(place) : put_off(place)) return;
    // A file that is gone or closed to us has nothing to show: the search goes on.
    const Contents contents = read_contents(path);
    if (contents.kind == Contents::Kind::text) search(place, contents.text, matcher);
    else ++m_looked_at;
}

// Pictures and programs are done with, big texts come last.
bool SearchRun::put_off(std::size_t place) {
    const std::string& path = (*m_job.files)[place];
    std::error_code error; // then reading it fails as well
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    if (error || size <= kWorthALook) return false;
    if (nothing_to_search(path)) {
        ++m_looked_at;
        return true;
    }
    if (size <= kBigFile) return false;
    const std::lock_guard lock(m_mutex);
    m_big.emplace_back(size, place);
    return true;
}

// A very big one begins like text, so somebody may expect matches in it: it is named.
bool SearchRun::leave_out(std::size_t place) {
    const std::string& path = (*m_job.files)[place];
    std::error_code error; // then reading it fails as well
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    if (error || size <= kLargestSearched) return false;
    const std::lock_guard lock(m_mutex);
    m_news.left_out.push_back(path);
    ++m_looked_at;
    return true;
}

void SearchRun::search(std::size_t place, std::string_view text, text::Matcher& matcher) {
    FileHits found;
    text::Matcher::End end = text::Matcher::End::done;
    const auto left = m_job.left.find((*m_job.files)[place]);
    if (left != m_job.left.end() && left->second.text == number_of(text)) {
        found.hits = *left->second.hits;
        m_hits += found.hits.size();
    } else {
        end = collect(text, matcher, found.hits);
    }
    ++m_looked_at;
    if (!found.hits.empty()) {
        found.place = place;
        found.path = (*m_job.files)[place];
        found.shown = from_root(found.path, m_job.root);
        const std::lock_guard lock(m_mutex);
        m_news.files.push_back(std::move(found));
    }
    if (end == text::Matcher::End::too_hard) {
        if (++m_hard_files > kMostHardFiles) return finish(End::too_hard);
        const std::lock_guard lock(m_mutex);
        m_news.given_up.push_back((*m_job.files)[place]);
    }
    if (m_hits > kMostHits) finish(End::too_many);
    else tell_soon();
}

text::Matcher::End SearchRun::collect(std::string_view text, text::Matcher& matcher, std::vector<Hit>& hits) {
    HitMaker maker(text, m_job.wanted.pattern);
    return matcher.each(text, [&](const text::Match& match) {
        // Nothing to show and nothing to click on.
        if (match.start == match.end) return !m_stopped;
        if (m_hits++ >= kMostHits) return false;
        hits.push_back(maker.make(match));
        return !m_stopped;
    }, &m_stopped);
}

// The first one to call it decides how the search ended.
void SearchRun::finish(End end, const std::string& trouble) {
    if (m_stopped.exchange(true)) return;
    {
        const std::lock_guard lock(m_mutex);
        m_news.over = true;
        m_news.end = end;
        m_news.trouble = trouble;
    }
    platform::on_window([self = shared_from_this()] { self->hand_over(); });
}

// News waits a moment, so that many small files make one piece of it. It never
// waits for the next file, which may be a slow one.
void SearchRun::tell_soon() {
    if (m_news_on_its_way.exchange(true)) return;
    platform::on_window([self = shared_from_this()] {
        platform::after(kBetweenNews, [self] { self->hand_over(); });
    });
}

void SearchRun::hand_over() {
    if (!m_tell) return;
    m_news_on_its_way = false; // first: what is found from now on needs a turn of its own
    News news;
    {
        const std::lock_guard lock(m_mutex);
        news = std::exchange(m_news, {});
    }
    const std::size_t all = std::max<std::size_t>(m_job.files->size(), 1);
    news.part = static_cast<float>(m_looked_at) / static_cast<float>(all);
    // After the last news another thread may still finish its file.
    const auto tell = news.over ? std::exchange(m_tell, nullptr) : m_tell;
    tell(std::move(news));
}

} // namespace guoi::project
