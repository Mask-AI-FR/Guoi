// From what is typed to the list of results: when a search starts, and how its
// answers come in.
#include "platform/tasks.hpp"
#include "project/search_state.hpp"

#include <algorithm>
#include <iterator>

namespace guoi::project {

namespace {

using Clock = std::chrono::steady_clock;

// Seconds between the last letter and the search. One letter is in nearly every
// file, and more of them are probably on the way.
constexpr float kPause = 0.12f;
constexpr float kLongPause = 0.4f;
// Until then a search is "at once": no line of progress, no "Stop", and the
// results of the question before stay, so that the list does not blink.
constexpr auto kSlow = std::chrono::milliseconds(300);

} // namespace

void SearchView::State::come_to_rest() {
    ++turn;
    if (run) std::exchange(run, nullptr)->stop();
    phase = Phase::resting;
}

void SearchView::State::ask_soon() {
    platform::repaint();
    // The list is being worked on. finish() asks when it is done.
    if (phase == Phase::replacing) return;
    come_to_rest();
    if (question.wanted.words.empty()) {
        answer = {};
        chosen.reset();
        return;
    }
    phase = Phase::waiting;
    platform::after(question.wanted.words.size() < 2 ? kLongPause : kPause, [weak = weak_from_this(), mine = turn] {
        const auto state = weak.lock();
        if (state && state->turn == mine) state->ask_now();
    });
}

void SearchView::State::ask_now() {
    // Somebody asks: now the new words count like all others.
    own_files.clear();
    answer.left_alone.clear();
    ask_again();
}

// The same question because files changed.
void SearchView::State::ask_again() {
    come_to_rest();
    phase = Phase::searching;
    since = Clock::now();
    part = 0;
    old_answer = true;
    coming = {.question = question};
    changed_paths.clear();
    all_changed = false;
    draw_when_slow();
    index.when_complete([weak = weak_from_this(), mine = turn] {
        const auto state = weak.lock();
        if (!state || state->turn != mine) return;
        state->index.list_files([weak, mine](std::shared_ptr<const std::vector<std::string>> files) {
            const auto now = weak.lock();
            if (now && now->turn == mine) now->go_through(std::move(files));
        });
    });
}

void SearchView::State::go_through(std::shared_ptr<const std::vector<std::string>> files) {
    SearchRun::Job job{question.wanted, index.root(), std::move(files), unsaved_texts(), OnlyIn(question.only_in, index.root()), own_files};
    run = SearchRun::start(std::move(job), [weak = weak_from_this()](SearchRun::News news) {
        if (const auto state = weak.lock()) state->take_in(std::move(news));
    });
}

void SearchView::State::take_in(SearchRun::News news) {
    platform::repaint();
    part = news.part;
    Answer& now = old_answer ? coming : answer;
    std::ranges::move(news.left_out, std::back_inserter(now.left_out));
    std::ranges::move(news.given_up, std::back_inserter(now.given_up));
    if (news.over) {
        now.end = news.end;
        now.trouble = std::move(news.trouble);
        run = nullptr;
        phase = Phase::resting;
    }
    if (!old_answer) return change_answer([&] { answer.results.add(std::move(news.files)); });
    coming.results.add(std::move(news.files));
    // The same question again: nobody should see the list being made anew.
    const bool again = answer.question == question;
    if (news.over || (!again && (!coming.results.empty() || takes_long()))) show_coming();
}

void SearchView::State::show_coming() {
    old_answer = false;
    if (answer.question == coming.question) {
        coming.results.close_like(answer.results);
        coming.left_alone = std::move(answer.left_alone);
    } else {
        chosen.reset();
        if (ui) ui->set_scroll_offset(key, 0);
    }
    change_answer([this] { answer = std::exchange(coming, {}); });
}

// Results come and go while somebody looks at them. What is chosen stays chosen,
// and what they look at stays where it is, unless they are at the very top.
void SearchView::State::change_answer(const std::function<void()>& change) {
    const std::size_t top = ui ? list.first_seen(*ui) : 0;
    std::optional<Results::Spot> at_top, at_chosen;
    if (top > 0 && top < answer.results.rows()) at_top = answer.results.spot_of(answer.results.row(top));
    if (chosen) at_chosen = answer.results.spot_of(*chosen);
    change();
    // "Nothing found" would be wrong when the new words hold the old ones.
    answer.all_replaced = answer.results.empty() && !own_files.empty();
    chosen = at_chosen ? answer.results.nearest(*at_chosen) : std::nullopt;
    const auto now = at_top ? answer.results.nearest(*at_top) : std::nullopt;
    if (now) list.shift(*ui, static_cast<std::ptrdiff_t>(answer.results.number_of(*now)) - static_cast<std::ptrdiff_t>(top));
}

void SearchView::State::stop() {
    platform::repaint();
    if (phase == Phase::replacing) return stop_replacing();
    come_to_rest();
    if (old_answer) show_coming();
    answer.cut_off = true;
}

bool SearchView::State::asks_again() const { return phase == Phase::searching && old_answer && answer.question == question; }

bool SearchView::State::list_is_right() const { return !answer.results.empty() && (phase == Phase::resting || asks_again()); }

bool SearchView::State::takes_long() const {
    return (phase == Phase::searching || phase == Phase::replacing) && Clock::now() - since >= kSlow;
}

void SearchView::State::draw_when_slow() {
    platform::after(std::chrono::duration<float>(kSlow).count() + 0.01f, [weak = weak_from_this(), mine = turn] {
        const auto state = weak.lock();
        if (state && state->turn == mine && state->takes_long()) platform::repaint();
    });
}

} // namespace guoi::project
