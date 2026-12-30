#include "project/search_view.hpp"

#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "project/listing.hpp"
#include "project/search_state.hpp"

#include <algorithm>
#include <utility>

namespace guoi::project {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;

namespace {

constexpr float kBetween = 6;

// Words that may need more than one line.
Element sentence(const std::string& words, bamboo::Color colour) {
    return look::label(words, colour, look::kSmallText).text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(1.4f);
}

// The first names a search leaves out. Somebody may look for words that stand
// only there.
std::string left_out(const std::vector<Entry>& entries) {
    constexpr std::size_t kNamed = 3;
    std::string names;
    std::size_t count = 0;
    for (const Entry& entry : entries) {
        if (entry.ignored && ++count <= kNamed) names += (names.empty() ? "" : ", ") + entry.name;
    }
    return count > kNamed ? names + " and more" : names;
}

} // namespace

std::string counted(std::size_t number, const char* one, const char* many) {
    std::string digits = std::to_string(number);
    for (std::size_t at = digits.size(); at > 3;) digits.insert(at -= 3, ",");
    return digits + " " + (number == 1 ? one : many);
}

SearchView::State::State(Index& project, Hooks callbacks)
    : index(project), hooks(std::move(callbacks)), key("search " + project.root()), list(key) {}

Element SearchView::State::build(Ui& now) {
    ui = &now;
    follow_typing();
    follow_changes();
    if (const auto wanted = std::exchange(wants_keyboard, std::nullopt)) write_in(*wanted);
    Element page = div().flex_col().grow().min_h(px(0)).gap(kBetween);
    page.child(words_field()).child(switches());
    if (replaces) page.child(replace_field());
    page.child(only_in_field());
    if (!answer.results.empty() || takes_long()) page.child(summary());
    for (Element& note : notes()) page.child(std::move(note));
    page.child(found());
    return page;
}

Element SearchView::State::words_field() {
    const std::weak_ptr<State> weak = weak_from_this();
    look::Field field;
    field.key = field_key("words");
    field.value = question.wanted.words;
    field.hint = "Search in all files";
    field.icon = "Search";
    field.clears = true;
    field.problem = answer.trouble;
    field.change = [weak](const std::string& words) {
        const auto state = weak.lock();
        if (!state) return;
        state->question.wanted.words = words;
        state->ask_soon();
    };
    field.look_at_key = [weak](int pressed, int mods) {
        const auto state = weak.lock();
        return state && state->on_field_key(pressed, mods);
    };
    return look::field(*ui, field).shrink(0);
}

Element SearchView::State::switches() {
    const std::weak_ptr<State> weak = weak_from_this();
    const auto one = [&](const char* icon, const char* tip, bool text::SearchFor::*way) {
        return look::icon_button(*ui, icon, tip, [weak, way] {
            if (const auto state = weak.lock()) state->turn_over(way);
        }, question.wanted.*way);
    };
    Element out = div().flex_row().items_center().gap(2).shrink(0);
    out.child(one("TextCaseTitle", "Match big and small letters (Alt C)", &text::SearchFor::match_case));
    out.child(one("Text", "Whole words only (Alt W)", &text::SearchFor::whole_word));
    out.child(one("RegularExpression", "Use a pattern, such as \\d+ (Alt R)", &text::SearchFor::pattern));
    out.child(bamboo::spacer());
    out.child(look::icon_button(*ui, "ArrowSwap", replaces ? "Only search (Ctrl Shift H)" : "Replace too (Ctrl Shift H)", [weak] {
        if (const auto state = weak.lock()) state->show_replacing(!state->replaces);
    }, replaces));
    return out;
}

Element SearchView::State::replace_field() {
    const std::weak_ptr<State> weak = weak_from_this();
    look::Field field;
    field.key = field_key("replacement");
    field.value = replacement;
    field.hint = "Replace with";
    field.icon = "ArrowSwap";
    field.change = [weak](const std::string& words) {
        const auto state = weak.lock();
        if (!state) return;
        state->replacement = words;
        platform::repaint();
    };
    field.look_at_key = [weak](int pressed, int mods) {
        const auto state = weak.lock();
        return state && state->on_field_key(pressed, mods);
    };
    return look::field(*ui, field).shrink(0);
}

Element SearchView::State::only_in_field() {
    const std::weak_ptr<State> weak = weak_from_this();
    look::Field field;
    field.key = field_key("only in");
    field.value = question.only_in;
    field.hint = "Files, such as *.py or shop/";
    field.icon = "Filter";
    field.clears = true;
    field.change = [weak](const std::string& words) {
        const auto state = weak.lock();
        if (!state) return;
        state->question.only_in = words;
        state->ask_soon();
    };
    field.look_at_key = [weak](int pressed, int mods) {
        const auto state = weak.lock();
        return state && state->on_field_key(pressed, mods);
    };
    return look::field(*ui, field).shrink(0);
}

// How much was found, and the button that belongs to it.
Element SearchView::State::summary() {
    const std::weak_ptr<State> weak = weak_from_this();
    std::string words = phase == Phase::replacing ? "Replacing" : "Searching";
    if (phase != Phase::replacing && !answer.results.empty()) {
        words = counted(answer.results.hits(), "match", "matches") + " in " + counted(answer.results.files().size(), "file", "files");
    }
    // Where the two do not fit side by side, the button goes below: the numbers are
    // what somebody decides by, so they are not cut to make room for it.
    Element out = div().flex_row().wrap().items_center().justify_end().gap(kBetween).pl(9).shrink(0);
    out.child(div().flex_row().items_center().h(px(26)).grow().min_w(px(0)).child(look::label(words, look::tokens().soft, look::kSmallText)));
    // On the lower edge and out of the flow: the list must not jump when it comes and goes.
    if (takes_long()) out.child(div().absolute().left(0).right(0).bottom(-4).flex_col().child(look::progress_line(part)));
    look::Button button;
    button.small = true;
    if (takes_long()) {
        button.words = "Stop";
        button.click = [weak] {
            if (const auto state = weak.lock()) state->stop();
        };
    } else if (replaces) {
        button.words = "Replace all";
        button.tip = "Ctrl Enter";
        button.enabled = can_replace_all();
        button.click = [weak] {
            if (const auto state = weak.lock()) state->ask_to_replace_all();
        };
    } else {
        return out;
    }
    return out.child(look::button(*ui, button));
}

// What somebody has to know before they trust the list.
std::vector<Element> SearchView::State::notes() {
    const look::Tokens& t = look::tokens();
    std::vector<Element> out;
    const auto add = [&](const std::string& words, bamboo::Color colour) -> Element& {
        return out.emplace_back(sentence(words, colour).px(9).shrink(0));
    };
    const auto names_of = [this](const std::vector<std::string>& paths) {
        std::string names;
        for (const std::string& path : paths) names += (names.empty() ? "" : "\n") + from_root(path, index.root());
        return names;
    };
    if (answer.end == SearchRun::End::too_many) add("There are more than 50,000 matches. Type more letters to see fewer.", t.soft);
    if (answer.cut_off) add("You stopped the search, so there may be more.", t.soft);
    if (answer.end == SearchRun::End::too_hard) {
        add("This pattern takes too long. Make it simpler.", t.error);
    } else if (!answer.given_up.empty()) {
        const std::string files = counted(answer.given_up.size(), "file", "files");
        look::tip(*ui, add("This pattern takes too long in " + files, t.soft), names_of(answer.given_up));
    }
    if (!answer.left_out.empty()) {
        look::tip(*ui, add(counted(answer.left_out.size(), "file over 10 MB was", "files over 10 MB were") + " left out", t.soft), names_of(answer.left_out));
    }
    if (!answer.left_alone.empty()) {
        std::string names;
        for (const auto& [path, why] : answer.left_alone) names += (names.empty() ? "" : "\n") + from_root(path, index.root()) + ": " + why;
        look::tip(*ui, add(counted(answer.left_alone.size(), "file was", "files were") + " left alone", t.error), names);
    }
    return out;
}

// What stands there instead of results.
Element SearchView::State::nothing_found() {
    // The last result went while the keyboard was on it.
    if (ui->surface_focused(key)) go_to_words();
    if (question.wanted.words.empty()) return look::empty_state(*ui, "Search", "Results appear as you type");
    if (!answer.trouble.empty()) return look::empty_state(*ui, "AlertTriangle", answer.trouble);
    // Nothing is known yet.
    if (answer.question.wanted.words.empty() || takes_long() || answer.end == SearchRun::End::too_hard) return div().grow();
    if (answer.all_replaced) return look::empty_state(*ui, "Checkmark", "Nothing left to replace");
    const std::string names = left_out(index.folder(index.root()));
    return look::empty_state(*ui, "Search", names.empty() ? "Nothing found" : "Nothing found. Not searched: " + names);
}

Element SearchView::State::found() {
    if (answer.results.empty()) return nothing_found();
    const std::weak_ptr<State> weak = weak_from_this();
    Element out = list.build(*ui, answer.results.rows(), [this](std::size_t number) { return row(number); });
    out.key(key).focusable();
    out.on_key([weak](int pressed, int action, int mods) {
        const auto state = weak.lock();
        return state && state->on_key(pressed, action, mods);
    });
    out.on_hover_leave([weak] {
        const auto state = weak.lock();
        if (state && std::exchange(state->pointed, std::nullopt)) platform::repaint();
    });
    return out;
}

void SearchView::State::turn_over(bool text::SearchFor::*way) {
    question.wanted.*way = !(question.wanted.*way);
    ask_soon();
}

bool SearchView::State::has_keyboard() const {
    return ui && (ui->surface_focused(key) || ui->focused_edit_key().starts_with(key + " "));
}

void SearchView::State::show_replacing(bool shown) {
    replaces = shown;
    if (ui) ui->focus_edit(field_key(shown ? "replacement" : "words"));
    platform::repaint();
}

// The field gets the keyboard and its words are chosen: typing takes their place.
void SearchView::State::write_in(Typing field) {
    const bool words = field == Typing::words;
    const std::string& typed = words ? question.wanted.words : replacement;
    look::fill_field(*ui, field_key(words ? "words" : "replacement"), typed, 0, typed.size());
}

SearchView::SearchView(Index& index, Hooks hooks) : m_state(std::make_shared<State>(index, std::move(hooks))) {
    index.also_tell([weak = std::weak_ptr<State>(m_state)](const std::vector<std::string>& paths) {
        if (const auto state = weak.lock()) state->files_changed(paths);
    });
}

SearchView::~SearchView() { m_state->come_to_rest(); }

Element SearchView::build(Ui& ui) { return m_state->build(ui); }

// Without words the former ones stay, chosen, so that typing takes their place.
void SearchView::start(const std::string& words) {
    const std::string first_line = words.substr(0, words.find('\n'));
    m_state->wants_keyboard = State::Typing::words;
    platform::repaint();
    if (first_line.empty() || first_line == m_state->question.wanted.words) return;
    m_state->question.wanted.words = first_line;
    m_state->ask_soon();
}

void SearchView::when_replaced(std::function<void()> then) { m_state->when_replaced(std::move(then)); }

void SearchView::start_replacing(const std::string& words) {
    // Somebody who is in here has typed the words already.
    if (m_state->has_keyboard()) return m_state->show_replacing(!m_state->replaces);
    start(words);
    m_state->replaces = true;
    // With the old words known, the new ones are what is still missing.
    if (!m_state->question.wanted.words.empty()) m_state->wants_keyboard = State::Typing::replacement;
}

} // namespace guoi::project
