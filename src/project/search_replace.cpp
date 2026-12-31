// Replacing from the list: one match, all of a file, or everything.
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "project/listing.hpp"
#include "project/search_state.hpp"

#include <algorithm>
#include <atomic>

namespace guoi::project {

namespace {

// A few files at a time, so that it can be stopped and shows how far it is.
constexpr std::size_t kFilesAtOnce = 64;
constexpr std::size_t kBytesAtOnce = 16 * 1024 * 1024;
// Writing is mostly waiting for the disk, so three are twice as fast as one.
constexpr int kWriters = 3;

struct Writing {
    explicit Writing(std::vector<ReplacePlan> all)
        : plans(std::move(all)), written(plans.size(), platform::Result<platform::Done>::failed("")) {}

    std::vector<ReplacePlan> plans;
    std::vector<platform::Result<platform::Done>> written; // at the same places
    std::atomic<std::size_t> next = 0;
    std::atomic<int> busy = kWriters;
};

// Writes all of them, then runs `then` on the window thread.
void write_all(const std::shared_ptr<Writing>& writing, const std::function<void()>& then) {
    for (int i = 0; i < kWriters; ++i) {
        platform::in_background([writing, then] {
            for (std::size_t at = writing->next++; at < writing->plans.size(); at = writing->next++) writing->written[at] = write_plan(writing->plans[at]);
            if (--writing->busy == 0) platform::on_window(then);
        });
    }
}

} // namespace

struct SearchView::State::Work {
    text::SearchFor wanted;
    std::string replacement;
    std::vector<ReplaceOrder> orders;
    std::size_t next = 0;    // the first that is not worked on yet
    bool stopped = false;
    bool ask_after = false;  // it came in the middle of a search, which has to begin again
    std::size_t matches = 0; // replaced
    std::size_t files = 0;
    std::vector<std::pair<std::string, std::string>> left_alone;
    std::unordered_map<std::string, std::vector<Hit>> hits; // of the files that are done, for the list
};

bool SearchView::State::can_replace() const { return replaces && list_is_right(); }

// "All" must not mean "all that were found so far".
bool SearchView::State::can_replace_all() const { return can_replace() && answer.end == SearchRun::End::all_done && !answer.cut_off; }

ReplaceOrder SearchView::State::order_for(const Results::Row& row) const {
    const FileHits& file = answer.results.files()[row.file];
    ReplaceOrder out;
    out.path = file.path;
    for (std::size_t i = 0; i < file.hits.size(); ++i) {
        const Hit& hit = file.hits[i];
        if (row.hit && *row.hit != i) out.others.push_back(hit.range);
        else out.places.push_back({hit.range, replaced(hit, answer.question.wanted, replacement), number_of(hit.line)});
    }
    return out;
}

void SearchView::State::replace(const Results::Row& row) {
    if (can_replace()) begin({order_for(row)});
}

void SearchView::State::ask_to_replace_all() {
    if (!can_replace_all()) return;
    // Worked out now: what happens after the yes is what the list shows.
    const auto orders = std::make_shared<std::vector<ReplaceOrder>>();
    for (std::size_t i = 0; i < answer.results.files().size(); ++i) orders->push_back(order_for({i, std::nullopt}));
    look::Question ask;
    ask.title = "Replace " + counted(answer.results.hits(), "match", "matches") + " in " + counted(orders->size(), "file", "files") + "?";
    ask.body = "Files that are open can be undone with Ctrl Z. The others are saved at once.";
    look::Button yes, no;
    yes.words = "Replace";
    yes.main = true;
    yes.click = [weak = weak_from_this(), orders] {
        const auto state = weak.lock();
        if (state && (state->phase == Phase::resting || state->asks_again())) state->begin(std::move(*orders));
    };
    no.words = "Cancel";
    ask.answers = {yes, no};
    look::ask(std::move(ask));
}

void SearchView::State::begin(std::vector<ReplaceOrder> orders) {
    const bool ask_after = asks_again();
    come_to_rest();
    phase = Phase::replacing;
    since = std::chrono::steady_clock::now();
    part = 0;
    answer.left_alone.clear();
    work = std::make_shared<Work>();
    work->ask_after = ask_after;
    work->wanted = answer.question.wanted;
    work->replacement = replacement;
    work->orders = std::move(orders);
    draw_when_slow();
    platform::repaint();
    go_on();
}

void SearchView::State::stop_replacing() { work->stopped = true; }

void SearchView::State::when_replaced(std::function<void()> then) {
    const bool asked_before = std::exchange(after_replacing, nullptr) != nullptr;
    if (phase != Phase::replacing || asked_before) return then();
    after_replacing = std::move(then);
}

void SearchView::State::go_on() {
    const std::size_t end = std::min(work->next + kFilesAtOnce, work->orders.size());
    if (work->stopped || work->next == end) return finish();
    const auto first = work->orders.begin();
    const auto orders = std::make_shared<std::vector<ReplaceOrder>>(first + static_cast<std::ptrdiff_t>(work->next), first + static_cast<std::ptrdiff_t>(end));
    for (ReplaceOrder& order : *orders) order.open = hooks.open_text ? hooks.open_text(order.path) : std::nullopt;
    platform::in_background(
        [orders, wanted = work->wanted, words = work->replacement] {
            std::vector<ReplacePlan> plans;
            std::size_t bytes = 0;
            for (const ReplaceOrder& order : *orders) {
                plans.push_back(plan_replace(order, wanted, words));
                bytes += plans.back().bytes.size();
                if (bytes > kBytesAtOnce) break; // the others come next time
            }
            return plans;
        },
        [weak = weak_from_this(), orders](std::vector<ReplacePlan> plans) {
            if (const auto state = weak.lock()) state->apply(std::move(plans), *orders);
        });
}

// While the plan was made somebody may have typed in the file, or closed it. One
// that was planned from the disk has no words that are only on the screen.
bool SearchView::State::still_the_same(const std::string& path, const std::optional<text::Text>& seen) const {
    const auto now = hooks.open_text ? hooks.open_text(path) : std::nullopt;
    return seen ? now && now->same_copy(*seen) : !now;
}

// Changes what is open, and sends the rest to the disk.
void SearchView::State::apply(std::vector<ReplacePlan> plans, const std::vector<ReplaceOrder>& orders) {
    work->next += plans.size();
    std::vector<ReplacePlan> to_write;
    for (std::size_t i = 0; i < plans.size(); ++i) {
        ReplacePlan& plan = plans[i];
        const std::optional<text::Text>& seen = orders[i].open;
        if (plan.trouble.empty() && !still_the_same(plan.path, seen)) plan.trouble = "It changed after the search";
        if (!plan.trouble.empty()) work->left_alone.emplace_back(plan.path, plan.trouble);
        else if (hooks.replace && hooks.replace(plan.path, plan.edits)) count_replaced(plan);
        else if (seen) work->left_alone.emplace_back(plan.path, "It was closed in the meantime");
        else to_write.push_back(std::move(plan));
    }
    const auto writing = std::make_shared<Writing>(std::move(to_write));
    write_all(writing, [weak = weak_from_this(), writing] {
        const auto state = weak.lock();
        if (!state) return;
        for (std::size_t i = 0; i < writing->plans.size(); ++i) {
            ReplacePlan& plan = writing->plans[i];
            const auto& written = writing->written[i];
            if (written) state->count_replaced(plan);
            else state->work->left_alone.emplace_back(plan.path, written.reason());
        }
        state->show_replaced();
        state->go_on();
    });
}

void SearchView::State::count_replaced(ReplacePlan& plan) {
    work->matches += plan.edits.size();
    ++work->files;
    own_files[plan.path] = plan.own;
    work->hits[plan.path] = std::move(plan.left);
}

void SearchView::State::show_replaced() {
    change_answer([this] { answer.results.change(std::exchange(work->hits, {})); });
    part = static_cast<float>(work->next) / static_cast<float>(work->orders.size());
    platform::repaint();
}

void SearchView::State::finish() {
    const std::shared_ptr<Work> done = std::exchange(work, nullptr);
    phase = Phase::resting;
    answer.left_alone = done->left_alone;
    // The list should show what is in these files now.
    for (const auto& [path, why] : done->left_alone) files_changed({path});
    const std::string where = done->files == 1 && done->orders.size() == 1 ? name_of(done->orders[0].path) : counted(done->files, "file", "files");
    std::string words;
    // One match that goes away in the list says enough by itself.
    if (done->matches > 1 || done->files > 1) words = "Replaced " + counted(done->matches, "match", "matches") + " in " + where;
    if (done->left_alone.size() == 1) {
        const auto& [path, why] = done->left_alone[0];
        words += (words.empty() ? "" : ". ") + name_of(path) + " was left alone: " + why;
    } else if (!done->left_alone.empty()) {
        words += (words.empty() ? "" : ". ") + counted(done->left_alone.size(), "file was", "files were") + " left alone";
    }
    if (!words.empty()) look::say(words, !done->left_alone.empty());
    platform::repaint();
    if (question != answer.question) ask_soon();
    else if (done->ask_after) ask_again();
    if (after_replacing) platform::on_window(std::exchange(after_replacing, nullptr));
}

} // namespace guoi::project
