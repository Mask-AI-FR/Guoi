#include "git/changes_view.hpp"

#include "git/changes_list.hpp"
#include "git/changes_state.hpp"
#include "git/next_step.hpp"
#include "git/plain_words.hpp"
#include "git/repository_chooser.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <utility>

namespace guoi::git {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;
using State = std::shared_ptr<ChangesState>;
using Owner = std::shared_ptr<Repository>;

constexpr float kWords = 12.5f;

Element wrapped(std::string_view words, bamboo::Color colour) {
    return look::label(words, colour, kWords).text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(1.4f).min_w(px(0));
}

// Words with a small button below them, on a surface of their own.
struct Notice {
    std::string_view icon;
    bamboo::Color colour;
    std::string words;
    std::vector<look::Button> buttons;
};
Element notice_view(Ui& ui, const Notice& notice) {
    Element out = div().flex_col().gap(8).shrink(0).px(10).py(9).rounded(8).bg(tokens().raise);
    Element line = div().flex_row().items_start().gap(8);
    line.child(div().shrink(0).pt(1).child(look::icon(notice.icon, 15, notice.colour)));
    out.child(std::move(line.child(wrapped(notice.words, tokens().text).grow())));
    if (notice.buttons.empty()) return out;
    Element row = div().flex_row().gap(6).pl(23);
    for (const look::Button& button : notice.buttons) row.child(look::button(ui, button));
    return out.child(std::move(row));
}

std::string what_is_unfinished(const std::string& busy) {
    if (busy == "merge") return "A merge is not finished.";
    if (busy == "rebase") return "Your commits are being moved on top of newer ones.";
    return busy == "revert" ? "A commit is being taken back." : "A commit is being copied to this branch.";
}

std::string words_for_unfinished(const Status& status) {
    const std::string what = what_is_unfinished(status.busy);
    const bool conflict = !status.files.empty() && status.files.front().what == What::conflict;
    if (conflict) return what + " Open the files in conflict, choose what stays, then press the button.";
    const bool look_first = status.busy != "rebase" && !status.files.empty();
    return what + (look_first ? " Look at the files, then press the button." : " Press the button to go on.");
}

Element unfinished_notice(Ui& ui, const State& state, const Owner& repository) {
    look::Button give_up{.words = "Give up", .enabled = !repository->working(), .small = true, .raised = true};
    give_up.click = [state, repository] { state->ask_to_give_up(repository); };
    return notice_view(ui, {.icon = "AlertTriangle", .colour = tokens().warning, .words = words_for_unfinished(repository->status()), .buttons = {give_up}});
}

Element no_branch_notice(Ui& ui, const State& state, const Owner& repository) {
    look::Button make{.words = "New branch", .enabled = !repository->working(), .small = true, .raised = true};
    make.click = [state, repository] { state->make_branch(repository); };
    return notice_view(ui, {.icon = "Info", .colour = tokens().info, .words = "You are looking at an older commit. Make a branch first if you want to change something here.", .buttons = {make}});
}

// After a commit. Older ones may wait for a push too, and go with it.
std::string saved_words(const Status& status) {
    if (status.ahead < 2) return "Commit saved. Push it to " + status.place + "?";
    return "Commit saved. " + count(status.ahead, "commit is", "commits are") + " only on this computer.";
}

// What came of the last command, and the button that fits to it.
Element news_line(Ui& ui, const State& state, const Owner& repository) {
    const Desk& desk = state->desk(*repository);
    const Status& status = repository->status();
    if (!desk.news.good) {
        const Step step = next_step(repository, desk.news.next, state->tell(repository), nullptr);
        std::vector<look::Button> buttons;
        if (!step.words.empty()) buttons.push_back({.words = step.words, .enabled = !repository->working(), .click = step.run, .small = true, .raised = true});
        return notice_view(ui, {.icon = "AlertTriangle", .colour = tokens().warning, .words = desk.news.words, .buttons = std::move(buttons)});
    }
    Element out = div().flex_row().items_center().gap(8).shrink(0).pl(9);
    const bool can_push = desk.just_committed && !status.remote.empty() && status.in_branch;
    out.child(wrapped(can_push ? saved_words(status) : desk.news.words, tokens().soft).grow());
    if (can_push) out.child(look::button(ui, {.words = "Push", .enabled = !repository->working(), .click = [state, repository] { state->push(repository); }, .small = true}));
    return out;
}

Element message_and_button(Ui& ui, const State& state, const Owner& repository) {
    Desk& desk = state->desk(*repository);
    const Status& status = repository->status();
    Element out = div().flex_col().gap(8).shrink(0);
    if (status.busy != "rebase") {
        look::Field field{.key = std::string(kMessageField), .value = desk.draft.message, .hint = "What did you change?", .many_lines = true, .height = 62};
        field.change = [state, repository](const std::string& typed) {
            Desk& own = state->desk(*repository);
            own.draft.message = typed;
            state->in_field = typed;
            own.news = {}; // the next commit has begun
            state->repositories.choose(repository->root());
            platform::repaint();
        };
        field.enter = [state, repository] { state->commit(repository); };
        field.look_at_key = [&ui, state, repository](int key, int mods) { return state->press_in_message(ui, repository, key, mods); };
        out.child(look::field(ui, field));
    }
    const CommitButton words = commit_button(desk.draft, status, repository->working());
    look::Button button{.words = repository->working() ? repository->doing() : words.words, .main = true, .enabled = words.enabled, .tip = words.tip};
    button.click = [state, repository] { state->commit(repository); };
    return out.child(look::button(ui, button).full_width().h(px(31)));
}

Element author_fields(Ui& ui, const State& state, const Owner& repository) {
    Desk& desk = state->desk(*repository);
    Element out = div().flex_col().gap(8).shrink(0);
    out.child(wrapped("Git writes a name and an e-mail into every commit. Yours are kept for this project only.", tokens().soft).pl(1));
    const auto field = [&](std::string_view key, const std::string& value, const std::string& hint, std::string Desk::*part) {
        look::Field one{.key = std::string(key), .value = value, .hint = hint};
        one.change = [state, repository, part](const std::string& typed) {
            state->desk(*repository).*part = typed;
            platform::repaint();
        };
        one.enter = [state, repository] { state->save_author(repository); };
        out.child(look::field(ui, one));
    };
    field(kNameField, desk.author, "Your name", &Desk::author);
    field(kEmailField, desk.email, "Your e-mail", &Desk::email);
    look::Button save{.words = "Save and commit", .main = true, .enabled = !desk.author.empty() && !desk.email.empty() && !repository->working()};
    save.click = [state, repository] { state->save_author(repository); };
    out.child(look::button(ui, save).full_width().h(px(31)));
    look::Button back{.words = "Not now", .click = [state, repository] {
        state->desk(*repository).asks_author = false;
        platform::repaint();
    }};
    return out.child(look::button(ui, back).full_width());
}

Element file_list(Ui& ui, const State& state, const Owner& repository) {
    ChangesList list{.root = repository->root(), .status = repository->status(), .draft = state->desk(*repository).draft, .shown = state->shown, .cursor = state->by_keyboard ? state->cursor : -1, .area = state->list_area};
    list.show = [&ui, state, repository](int row) { state->click(ui, *repository, row); };
    list.flip = [state, repository](int row) { state->flip(*repository, row); };
    list.menu = [&ui, state, repository](int row, float x, float y) { look::open_menu(x, y, state->menu_of(ui, repository, row)); };
    list.press = [&ui, state, repository](int key, int mods) { return state->press(ui, repository, key, mods); };
    list.laid_out = [state](bamboo::Rect area) {
        const bool same = state->list_area.w == area.w && state->list_area.h == area.h;
        state->list_area = area;
        if (!same) platform::repaint();
    };
    return changes_list(ui, list);
}

// For Git nothing changed, but the person did type something.
Element unsaved_page(Ui& ui, const State& state, const Owner& repository, const std::vector<std::string>& paths) {
    const bool one = paths.size() == 1;
    look::Button save{.words = "Save", .main = true};
    // Why it did not work is said by the one who saves.
    save.click = [state, repository, paths] { state->unsaved.save(paths, [repository](bool) { repository->refresh(); }); };
    return look::empty_state(ui, "Save", names(paths) + (one ? " is not saved yet. Save it to see its changes." : " are not saved yet. Save them to see their changes."), save);
}

bool can_push(const Status& status) { return status.ahead > 0 && !status.remote.empty() && status.in_branch; }

// When there is something to push or to get, the page without changes speaks of
// that, and what came of the last command has to stand above it.
bool clean_page_says_it(const Desk& desk, const Status& status) { return desk.news.good && (desk.just_committed || (status.behind == 0 && !can_push(status))); }

// Nothing to commit: say so, and what is left to do between here and the server.
Element clean_page(Ui& ui, const State& state, const Owner& repository) {
    const Status& status = repository->status();
    const Desk& desk = state->desk(*repository);
    const bool idle = !repository->working();
    const bool has_news = desk.news.good && !desk.news.words.empty();
    const std::string words = desk.just_committed ? "Commit saved." : has_news ? desk.news.words : "No changes. Everything is saved in Git.";
    const look::Button pull{.words = "Get " + count(status.behind, "new commit", "new commits"), .main = true, .enabled = idle, .click = [state, repository] { state->pull(repository); }};
    const look::Button push{.words = "Push " + count(status.ahead, "commit", "commits"), .main = true, .enabled = idle, .click = [state, repository] { state->push(repository); }};
    if (!idle) return look::empty_state(ui, "ArrowSync", repository->doing());
    if (status.behind > 0) return look::empty_state(ui, "ArrowDownload", status.source + " has " + count(status.behind, "new commit", "new commits") + " for this branch.", pull);
    if (can_push(status) && desk.just_committed) return look::empty_state(ui, "CheckmarkCircle", saved_words(status), push);
    if (can_push(status)) return look::empty_state(ui, "ArrowUpload", count(status.ahead, "commit is", "commits are") + " only on this computer.", push);
    if (const auto typed = state->unsaved_in(*repository); !typed.empty() && !has_news) return unsaved_page(ui, state, repository, typed);
    if (status.upstream.empty()) return look::empty_state(ui, "CheckmarkCircle", words);
    look::Button look_for_more{.words = "Get new commits", .enabled = idle, .tip = "Ask " + status.source + " for commits of others", .click = pull.click};
    return look::empty_state(ui, "CheckmarkCircle", words, look_for_more);
}

Element problem_page(Ui& ui, const Owner& repository) {
    return look::empty_state(ui, "AlertTriangle", repository->status().problem, {.words = "Try again", .click = [repository] { repository->refresh(); }});
}

Element no_git_page(Ui& ui, const State& state) {
    look::Button start{.words = "Start with Git", .main = true};
    start.click = [state] {
        state->repositories.create([](const Outcome& outcome) { look::say(outcome.words, !outcome.good); });
    };
    return look::empty_state(ui, "GitCommit", "This folder is not saved in Git yet. Git keeps every version of your files, so you can always go back.", start);
}

Element page_of(Ui& ui, const State& state, const Owner& repository) {
    const Status& status = repository->status();
    const Desk& desk = state->desk(*repository);
    if (!status.problem.empty() && status.files.empty()) return problem_page(ui, repository);
    if (!status.known) return div().grow();
    const bool clean = status.files.empty() && status.busy.empty();
    Element out = div().flex_col().grow().min_h(px(0)).gap(10);
    if (!status.busy.empty()) out.child(unfinished_notice(ui, state, repository));
    else if (!status.in_branch) out.child(no_branch_notice(ui, state, repository));
    if (clean) {
        if (!desk.news.words.empty() && !clean_page_says_it(desk, status)) out.child(news_line(ui, state, repository));
        return out.child(clean_page(ui, state, repository));
    }
    out.child(desk.asks_author ? author_fields(ui, state, repository) : message_and_button(ui, state, repository));
    if (!desk.news.words.empty()) out.child(news_line(ui, state, repository));
    return out.child(file_list(ui, state, repository));
}

} // namespace

ChangesView::ChangesView(Repositories& repositories, std::function<void(const std::string&)> open_diff) : m_state(std::make_shared<ChangesState>(repositories)) {
    m_state->open_diff = std::move(open_diff);
}

ChangesView::~ChangesView() = default;

void ChangesView::focus_message() { m_state->wants_field = kMessageField; }
void ChangesView::on_open_file(std::function<void(const std::string&)> open) { m_state->open_file = std::move(open); }
void ChangesView::on_unsaved(UnsavedTexts unsaved) { m_state->unsaved = std::move(unsaved); }
void ChangesView::set_shown(const std::string& path) { m_state->shown = path; }

std::vector<keys::Command> ChangesView::commands() {
    const State state = m_state;
    const auto current = state->repositories.current();
    const auto ready = [current] { return current && current->status().known && !current->working(); };
    std::vector<keys::Command> out;
    out.push_back({.id = "changes.commit", .title = "Commit the chosen files", .run = [state, current] { state->commit(current); },
                   .enabled = [state, current, ready] { return ready() && commit_button(state->desk(*current).draft, current->status(), false).enabled; }});
    out.push_back({.id = "changes.push", .title = "Push commits", .run = [state, current] { state->push(current); }, .enabled = [current, ready] { return ready() && !current->status().remote.empty(); }});
    out.push_back({.id = "changes.pull", .title = "Get new commits", .run = [state, current] { state->pull(current); }, .enabled = [current, ready] { return ready() && !current->status().upstream.empty(); }});
    out.push_back({.id = "changes.branch", .title = "New branch", .run = [state, current] { state->make_branch(current); }, .enabled = ready});
    return out;
}

bamboo::Element ChangesView::build(bamboo::Ui& ui) {
    const State state = m_state;
    Repositories& repositories = state->repositories;
    const auto current = repositories.current();
    Element out = div().flex_col().grow().min_h(px(0)).gap(10);
    if (!current) return out.child(repositories.looked() ? no_git_page(ui, state) : div().grow());
    state->catch_up(*current);
    state->fill_message(ui, *current);
    state->watch_keyboard(ui, *current);
    if (!state->wants_field.empty()) ui.focus_edit(std::exchange(state->wants_field, {}));
    if (repositories.all().size() > 1) out.child(repository_chooser(ui, repositories, state->chooser));
    return out.child(page_of(ui, state, current));
}

} // namespace guoi::git
