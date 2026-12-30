#include "terminal/tabs.hpp"

#include "platform/tasks.hpp"
#include "terminal/tab_names.hpp"

#include <algorithm>
#include <chrono>
#include <thread>
#include <utility>

namespace guoi::terminal {

namespace {

constexpr float kStartsHidden = 0.25f; // without a place on the screen by then it starts anyway
constexpr Size kSizeHidden{100, 24};
constexpr float kNamesRest = 0.3f;
constexpr double kNobodyLooks = 0.5;
constexpr double kPatience = 5;       // for programs that are asked to end: servers finish what they do
constexpr double kLastPatience = 0.3; // the same while the window waits for it

std::string listed(const std::vector<std::string>& names) {
    std::string out;
    for (std::size_t i = 0; i < names.size(); ++i) out += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
    return out;
}

void ask_programs_to_end(const Tab& tab, double patience) {
    if (!tab.pane->session) return;
    // A server that was put in the background of a shell with nohup goes on,
    // like with any other terminal. Nothing of a run does.
    tab.pane->session->end(tab.run.empty() ? Ending::Way::hang_up : Ending::Way::stop, patience);
}

bool is_gone(const Tab& tab) { return !tab.pane->session || tab.pane->session->is_gone(); }

} // namespace

bool Tab::works() const {
    if (again) return true;
    return pane->session ? pane->session->busy() : !run.empty();
}

// ── Opening ────────────────────────────────────────────────────────────────

std::shared_ptr<Pane> Terminals::State::make_pane(const std::string& place, const std::string& command) {
    const int number = ++m_last_number;
    const auto tell = [this, number](void (State::*task)(int)) { return callback([task, number](State& own) { (own.*task)(number); }); };
    auto pane = std::make_shared<Pane>(number, place.empty() ? folder : place, command,
                                       Pane::Hooks{hooks.open, tell(&State::changed), tell(&State::rang), tell(&State::ended), tell(&State::gone)});
    pane->area = area;
    platform::after(kStartsHidden, pane->callback([](Pane& own) {
        if (!own.session) own.start(own.ui && own.area.w > 0 ? own.size_that_fits() : kSizeHidden);
    }));
    return pane;
}

void Terminals::State::add(Tab tab) {
    tab.id = tab.pane->number;
    const int id = tab.id;
    tabs.push_back(std::move(tab));
    take_names();
    choose(id);
}

void Terminals::State::open(const std::string& place) { add({.pane = make_pane(place, {})}); }

void Terminals::State::run(const std::string& title, const std::string& command) {
    // Closed a moment ago, and still ending: it comes back.
    const auto left = std::ranges::find(leaving, title, &Tab::run);
    if (left != leaving.end()) {
        tabs.push_back(std::move(*left));
        leaving.erase(left);
    }
    Tab* before = run_named(title);
    if (!before) return add({.pane = make_pane({}, command), .run = title, .command = command});
    before->command = command;
    choose(before->id);
    if (is_gone(*before)) return renew(*before);
    before->again = true;
    // Asking twice makes some programs leave at once, without cleaning up.
    if (!before->pane->session->was_stopped()) ask_programs_to_end(*before, kPatience);
}

// The newest command takes the place of the one before.
void Terminals::State::renew(Tab& tab) {
    if (tab.id == chosen && has_keyboard()) take_keyboard();
    tab.again = false;
    tab.pane = make_pane({}, tab.command);
    platform::repaint();
}

void Terminals::State::choose(int id) {
    Tab* found = tab(id);
    if (!found) return;
    if (has_keyboard()) take_keyboard();
    chosen = id;
    found->rang = false;
    platform::repaint();
}

// What is typed until then must not run in the terminal before.
void Terminals::State::take_keyboard() {
    wants_focus = true;
    look::hold_typing();
    platform::repaint();
}

void Terminals::State::step(int by) {
    const auto now = std::ranges::find(tabs, chosen, &Tab::id);
    if (now == tabs.end()) return;
    const auto count = static_cast<std::ptrdiff_t>(tabs.size());
    choose(tabs[static_cast<std::size_t>((now - tabs.begin() + by + count) % count)].id);
}

// ── Closing ────────────────────────────────────────────────────────────────

void Terminals::State::stop(const std::string& title) {
    Tab* found = run_named(title);
    if (!found) return;
    found->again = false;
    if (!found->pane->session) return close_now(found->id); // it has not even begun
    // Who asks a second time does not want to wait any longer.
    ask_programs_to_end(*found, found->pane->session->was_stopped() ? 0 : kPatience);
}

void Terminals::State::close(const std::vector<int>& ids) {
    std::vector<std::string> working;
    const std::vector<std::string> called = names();
    for (std::size_t i = 0; i < tabs.size(); ++i) {
        if (tabs[i].works() && std::ranges::find(ids, tabs[i].id) != ids.end()) working.push_back(called[i]);
    }
    const auto go_on = callback([ids](State& own) {
        for (const int id : ids) own.close_now(id);
    });
    if (working.empty()) return go_on();
    const bool one = working.size() == 1;
    look::Question question;
    question.title = one ? "Stop what runs in the terminal?" : "Stop what runs in the terminals?";
    question.body = listed(working) + (one ? " is still working. It ends when you go on." : " are still working. They end when you go on.");
    question.answers = {{.words = "Stop and close", .main = true, .click = go_on}, {.words = "Cancel"}};
    look::ask(std::move(question));
}

void Terminals::State::close_others(int id) {
    std::vector<int> others;
    for (const Tab& tab : tabs) {
        if (tab.id != id) others.push_back(tab.id);
    }
    choose(id);
    close(others);
}

void Terminals::State::close_now(int id) {
    const auto found = std::ranges::find(tabs, id, &Tab::id);
    if (found == tabs.end()) return;
    if (id == chosen && has_keyboard()) take_keyboard();
    const auto place = static_cast<std::size_t>(found - tabs.begin());
    ask_programs_to_end(*found, kPatience);
    if (!is_gone(*found)) leaving.push_back(std::move(*found));
    tabs.erase(found);
    if (id == chosen && !tabs.empty()) choose(tabs[std::min(place, tabs.size() - 1)].id);
    platform::repaint();
    if (tabs.empty() && hooks.hide) hooks.hide();
}

// The window goes away and waits, but not for long: most programs end at once.
// What is left after it is ended without asking, when the terminals are destroyed.
void Terminals::State::end_everything() {
    std::ranges::move(tabs, std::back_inserter(leaving));
    tabs.clear();
    for (const Tab& tab : leaving) ask_programs_to_end(tab, kLastPatience);
    const double until = seconds_now() + kLastPatience + 0.1;
    while (seconds_now() < until && !std::ranges::all_of(leaving, is_gone)) std::this_thread::sleep_for(std::chrono::milliseconds(3));
}

// ── News ───────────────────────────────────────────────────────────────────

void Terminals::State::begin_picture() {
    m_drawn = true;
    if (std::exchange(m_shade, look::shade()) == look::shade()) return;
    for (const Tab& tab : tabs) tab.pane->restyle();
}

void Terminals::State::changed(int number) {
    const Tab* found = showing(number);
    if (!found) return;
    // The name follows a little later: a shell answers a key before it starts
    // the program it was told to start.
    if (found->run.empty() && !std::exchange(m_names_asked, true)) {
        platform::after(kNamesRest, callback([](State& own) {
            own.m_names_asked = false;
            own.take_names();
        }));
    }
    const double now = seconds_now();
    if (found->id == chosen && std::exchange(m_drawn, false)) {
        m_asked_picture = now;
        platform::repaint();
    } else if (found->id != chosen || now - m_asked_picture > kNobodyLooks) {
        found->pane->session->set_watched(false); // the panel is closed, or another tab is in front
    }
}

void Terminals::State::rang(int number) {
    Tab* found = showing(number);
    if (!found || found->id == chosen || std::exchange(found->rang, true)) return;
    platform::repaint();
}

void Terminals::State::ended(int number) {
    const Tab* found = showing(number);
    if (!found) return;
    platform::repaint();
    const Session& session = *found->pane->session;
    if (found->run.empty()) {
        if (!session.failed_at_once()) close_now(found->id);
    } else if (!session.was_stopped() && hooks.ran) {
        hooks.ran(session.code());
    }
}

void Terminals::State::gone(int number) {
    std::erase_if(leaving, [number](const Tab& tab) { return tab.pane->number == number; });
    Tab* found = showing(number);
    if (found && found->again) renew(*found);
}

// ── Names ──────────────────────────────────────────────────────────────────

void Terminals::State::take_names() {
    for (Tab& tab : tabs) {
        std::string now = tab.run;
        if (now.empty()) now = tab.pane->session ? name_of(*tab.pane->session) : name_of_folder(tab.pane->folder);
        if (now.empty() || now == tab.name) continue; // it has just ended: the last name was a good one
        tab.name = std::move(now);
        platform::repaint();
    }
}

void Terminals::State::rename(int id, const std::string& name) {
    Tab* found = tab(id);
    if (!found) return;
    const std::size_t first = name.find_first_not_of(' ');
    // Nothing: it finds a name by itself again.
    found->given = first == std::string::npos ? std::string() : name.substr(first, name.find_last_not_of(' ') + 1 - first);
    platform::repaint();
}

void Terminals::State::begin_rename(int id) {
    const auto found = std::ranges::find(tabs, id, &Tab::id);
    if (found == tabs.end() || !ui) return;
    row->begin_rename(*ui, id, names()[static_cast<std::size_t>(found - tabs.begin())]);
}

std::vector<std::string> Terminals::State::names() const {
    std::vector<std::string> out;
    for (const Tab& tab : tabs) out.push_back(tab.given.empty() ? tab.name : tab.given);
    return told_apart(std::move(out));
}

std::vector<TabView> Terminals::State::views() const {
    std::vector<TabView> out;
    std::vector<std::string> called = names();
    for (std::size_t i = 0; i < tabs.size(); ++i) {
        const Tab& tab = tabs[i];
        TabView view{.id = tab.id, .name = std::move(called[i]), .rang = tab.rang};
        if (!tab.run.empty()) {
            const bool failed = tab.pane->session && tab.pane->session->failed();
            view.mark = tab.works() ? TabView::Mark::running : failed ? TabView::Mark::failed : TabView::Mark::done;
        }
        out.push_back(std::move(view));
    }
    return out;
}

// ── Finding ────────────────────────────────────────────────────────────────

Tab* Terminals::State::tab(int id) {
    const auto found = std::ranges::find(tabs, id, &Tab::id);
    return found == tabs.end() ? nullptr : &*found;
}

Tab* Terminals::State::showing(int number) {
    const auto found = std::ranges::find(tabs, number, [](const Tab& tab) { return tab.pane->number; });
    return found == tabs.end() ? nullptr : &*found;
}

Tab* Terminals::State::run_named(const std::string& title) {
    const auto found = std::ranges::find(tabs, title, &Tab::run);
    return found == tabs.end() ? nullptr : &*found;
}

bool Terminals::State::has_keyboard() const {
    const auto found = std::ranges::find(tabs, chosen, &Tab::id);
    return ui && found != tabs.end() && ui->surface_focused(found->pane->key);
}

} // namespace guoi::terminal
