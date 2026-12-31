// What the search in all files remembers between two drawings. One job per file:
// search_view.cpp puts the page together, search_rows.cpp draws the results,
// search_keys.cpp is the keyboard, search_asking.cpp asks and takes the answers
// in, search_follow.cpp keeps them true when files change, search_replace.cpp replaces.
#pragma once

#include "look/widgets.hpp"
#include "project/long_list.hpp"
#include "project/replace.hpp"
#include "project/results.hpp"
#include "project/search_run.hpp"
#include "project/search_view.hpp"

#include <chrono>
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace guoi::project {

struct SearchView::State : std::enable_shared_from_this<SearchView::State> {
    State(Index& project, Hooks callbacks);

    Index& index;
    const Hooks hooks;
    const std::string key; // of the list; the keyboard and the scrolling go by it
    LongList list;
    bamboo::Ui* ui = nullptr; // of the last drawing

    // What is typed.
    struct Question {
        text::SearchFor wanted;
        std::string only_in;
        friend bool operator==(const Question&, const Question&) = default;
    };
    Question question;
    std::string replacement;
    bool replaces = false; // the field for the new words is open
    enum class Typing { words, replacement };
    std::optional<Typing> wants_keyboard; // the field that gets it in the next drawing

    // What is on screen. It may still belong to the question before.
    struct Answer {
        Question question;
        Results results;
        SearchRun::End end = SearchRun::End::all_done;
        bool cut_off = false;              // the person stopped it
        bool all_replaced = false;         // that is why nothing is in the list
        std::string trouble;               // what is wrong with the pattern
        std::vector<std::string> left_out; // too big
        std::vector<std::string> given_up; // the pattern takes too long in them
        std::vector<std::pair<std::string, std::string>> left_alone; // not replaced: the file, and why
    };
    Answer answer;
    std::optional<Results::Row> chosen;
    bool by_keyboard = false; // it was chosen with the arrows, so it shows a border
    std::optional<std::size_t> pointed; // the row under the pointer

    // search_view.cpp
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element words_field();
    [[nodiscard]] bamboo::Element switches();
    [[nodiscard]] bamboo::Element replace_field();
    [[nodiscard]] bamboo::Element only_in_field();
    [[nodiscard]] bamboo::Element summary();
    [[nodiscard]] std::vector<bamboo::Element> notes();
    [[nodiscard]] bamboo::Element found();
    [[nodiscard]] bamboo::Element nothing_found();
    [[nodiscard]] std::string field_key(const char* name) const { return key + " " + name; }
    [[nodiscard]] bool has_keyboard() const;
    void turn_over(bool text::SearchFor::*way);
    void show_replacing(bool shown);
    void write_in(Typing field);

    // search_rows.cpp
    [[nodiscard]] bamboo::Element row(std::size_t number);
    [[nodiscard]] look::Row row_for(const Results::Row& row);
    [[nodiscard]] bamboo::Element file_row(const Results::Row& row);
    [[nodiscard]] bamboo::Element hit_row(const Results::Row& row);
    [[nodiscard]] float row_width() const;
    [[nodiscard]] bamboo::Element line_of(const Hit& whole, bool strong, float room);
    [[nodiscard]] bamboo::Element replace_button(const Results::Row& row);
    void watch_pointer(bamboo::Element& out, std::size_t number);
    [[nodiscard]] std::function<void()> with_row(const Results::Row& row, void (State::*act)(const Results::Row&));
    void click(const Results::Row& row);

    // search_keys.cpp
    [[nodiscard]] bool on_key(int pressed, int action, int mods);
    [[nodiscard]] bool on_field_key(int pressed, int mods);
    [[nodiscard]] bool tab_in_words(int mods);
    [[nodiscard]] bool on_row_key(int pressed, const Results::Row& row);
    void step_to(std::ptrdiff_t number);
    void open_or_close(std::size_t file, bool open);
    void go_to_list();
    void go_to_words();

    // search_asking.cpp
    enum class Phase { resting, waiting, searching, replacing };
    Phase phase = Phase::resting;
    int turn = 0;            // of the newest question: what comes for an older one is dropped
    std::shared_ptr<SearchRun> run;
    std::chrono::steady_clock::time_point since; // when the search or the replacing began
    bool old_answer = false; // the list still shows what was found before
    Answer coming;           // what will take its place
    float part = 0;
    void ask_soon();
    void ask_now();
    void ask_again();
    void stop();
    void come_to_rest();
    // The same question, because files changed. The list stays on the screen until
    // the end of it, and everything in it can be used meanwhile.
    [[nodiscard]] bool asks_again() const;
    [[nodiscard]] bool list_is_right() const; // it belongs to what is typed
    [[nodiscard]] bool takes_long() const;
    void draw_when_slow();
    void go_through(std::shared_ptr<const std::vector<std::string>> files);
    void take_in(SearchRun::News news);
    void show_coming();
    void change_answer(const std::function<void()>& change);

    // search_follow.cpp
    std::unordered_set<std::string> changed_paths; // since the list was made
    bool all_changed = false;
    int looks = 0; // at changed files, going on right now
    std::map<std::string, text::Text> last_unsaved; // of open files, at the last drawing
    std::unordered_map<std::string, Left> own_files; // what this view replaced in
    void files_changed(const std::vector<std::string>& paths);
    void follow_typing();
    void follow_changes();
    [[nodiscard]] std::map<std::string, text::Text> unsaved_texts() const;
    [[nodiscard]] bool may_begin_again() const;
    [[nodiscard]] std::vector<std::string> changed_in_list();
    void look_again(const std::vector<std::string>& files);
    void look_for_new(const std::vector<std::string>& paths);

    // search_replace.cpp
    struct Work;
    std::shared_ptr<Work> work; // while something is replaced
    std::function<void()> after_replacing; // somebody waits for the end of it
    void when_replaced(std::function<void()> then);
    [[nodiscard]] bool can_replace() const;
    [[nodiscard]] bool can_replace_all() const;
    [[nodiscard]] ReplaceOrder order_for(const Results::Row& row) const;
    void replace(const Results::Row& row);
    void ask_to_replace_all();
    void begin(std::vector<ReplaceOrder> orders);
    void stop_replacing();
    void go_on();
    [[nodiscard]] bool still_the_same(const std::string& path, const std::optional<text::Text>& seen) const;
    void apply(std::vector<ReplacePlan> plans, const std::vector<ReplaceOrder>& orders);
    void count_replaced(ReplacePlan& plan);
    void show_replaced();
    void finish();
};

// "1 match", "1,234 matches".
[[nodiscard]] std::string counted(std::size_t number, const char* one, const char* many);

} // namespace guoi::project
