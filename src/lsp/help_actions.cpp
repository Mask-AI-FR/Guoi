// What one can do with a name: go to it, find it, change it. And formatting.
#include "complete/words.hpp"
#include "lsp/answers.hpp"
#include "lsp/help_state.hpp"
#include "lsp/offers.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <algorithm>

namespace guoi::lsp {

namespace {

constexpr float kLong = 0.8f; // after this long somebody wonders whether the key did anything

bool is_at(const Place& place, const std::string& path, text::Position at) { return place.path == path && place.range.start <= at && at <= place.range.end; }

std::string counted(std::size_t count, const char* one, const char* many) { return std::to_string(count) + " " + (count == 1 ? one : many); }

} // namespace

bool Help::State::can_ask() const {
    if (path.empty()) {
        look::say("Save this file first, then Guoi can help with it");
        return false;
    }
    if (servers.info(language).state == lsp::State::ready) return true;
    offer(servers, language);
    return false;
}

std::string Help::State::name_at(text::Position at) const {
    const text::Text& text = document.text();
    const std::string_view signs = complete::name_signs(language);
    return text.slice(text.offset(complete::name_start(text, at, signs)), text.offset(complete::name_end(text, at, signs)));
}

// Right behind a word one means that word, but some servers look only at the
// sign that comes next.
text::Position Help::State::asked_place() const {
    const text::Position caret = view.caret();
    const std::string_view signs = complete::name_signs(language);
    const text::Position start = complete::name_start(document.text(), caret, signs);
    return start < caret && complete::name_end(document.text(), caret, signs) == caret ? start : caret;
}

int Help::State::begin(const std::string& what) {
    const int turn = ++action;
    platform::after(kLong, [weak = weak_from_this(), turn, what] {
        const auto self = weak.lock();
        if (self && self->action == turn) look::say(what);
    });
    return turn;
}

void Help::State::go_to_definition(text::Position at) {
    if (!can_ask()) return;
    const int turn = begin("Looking for the definition");
    servers.definition(path, at, [weak = weak_from_this(), turn, at, version = document.version()](std::vector<Place> places) {
        const auto self = weak.lock();
        if (!self || !self->still(turn, version)) return;
        ++self->action;
        if (places.empty()) return look::say("No definition found");
        // Already there: then the other way round is what somebody wants.
        if (places.size() == 1 && is_at(places.front(), self->path, at)) return self->find_uses(at);
        if (places.size() == 1) return self->hooks.open(places.front());
        self->hooks.choose("Definitions of " + self->name_at(at), places);
    });
}

void Help::State::find_uses(text::Position at) {
    if (!can_ask()) return;
    const int turn = begin("Looking for uses");
    servers.references(path, at, [weak = weak_from_this(), turn, at, version = document.version()](std::vector<Place> places) {
        const auto self = weak.lock();
        if (!self || !self->still(turn, version)) return;
        ++self->action;
        const std::string name = self->name_at(at);
        if (places.empty()) return look::say("No uses found");
        if (places.size() == 1 && is_at(places.front(), self->path, at)) return look::say("No other uses of " + name);
        if (places.size() == 1) return self->hooks.open(places.front());
        self->hooks.choose("Uses of " + name, places);
    });
}

void Help::State::rename(text::Position at) {
    if (!can_ask()) return;
    const int turn = begin("Asking what can be renamed");
    servers.name_at(path, at, [weak = weak_from_this(), turn, at, version = document.version()](std::optional<std::string> name) {
        const auto self = weak.lock();
        if (!self || !self->still(turn, version)) return;
        ++self->action;
        if (!name) return look::say("This cannot be renamed");
        look::Question question;
        question.title = "Rename " + *name;
        question.body = "Its new name is written everywhere in this project.";
        question.wants_text = true;
        question.text = *name;
        question.check = [](const std::string& now) { return now.find_first_not_of(' ') == std::string::npos ? std::string("Write a name") : std::string(); };
        look::Button yes{.words = "Rename", .main = true};
        yes.click = [weak, at, version, old = *name] {
            const auto again = weak.lock();
            if (again && look::answer_text() != old) again->rename_to(at, look::answer_text(), version);
        };
        question.answers = {std::move(yes), look::Button{.words = "Cancel"}};
        look::ask(std::move(question));
    });
}

void Help::State::rename_to(text::Position at, const std::string& name, std::uint64_t version) {
    constexpr const char* kChanged = "The code changed in the meantime, so nothing was renamed";
    // Another program can write into the file behind the question. Then another word may stand at this place.
    if (document.version() != version) return look::say(kChanged, true);
    const int turn = begin("Renaming");
    servers.rename(path, at, name, [weak = weak_from_this(), turn, version](std::vector<FileEdit> edits, const std::string& problem) {
        const auto self = weak.lock();
        if (!self) return;
        // Somebody said yes to this, so another action does not end it.
        if (self->action == turn) ++self->action;
        if (self->document.version() != version) return look::say(kChanged, true);
        if (edits.empty()) return look::say(problem.empty() ? "Nothing was renamed" : problem, true);
        if (!self->hooks.apply(edits)) return look::say("Not every file could be changed", true);
        std::size_t places = 0;
        for (const FileEdit& edit : edits) places += edit.edits.size();
        // What happened in other files cannot be seen from here. When one of
        // them is not open, the window says that it changed it on disk.
        const bool all_open = std::all_of(edits.begin(), edits.end(), [&self](const FileEdit& edit) { return self->servers.is_open(edit.path); });
        if (edits.size() > 1 && all_open) look::say("Changed " + counted(places, "place", "places") + " in " + counted(edits.size(), "file", "files"));
    });
}

void Help::State::format_now() {
    if (!can_ask()) return;
    const Info info = servers.info(language);
    if (!info.formats) return look::say(info.server + " cannot format " + language.name);
    const int turn = begin("Formatting");
    format(tab_size, tabs, [weak = weak_from_this(), turn](bool changed) {
        const auto self = weak.lock();
        if (!self || self->action != turn) return;
        ++self->action;
        if (!changed) look::say("Nothing to format");
    });
}

void Help::State::format(int size, bool with_tabs, std::function<void(bool changed)> done) {
    servers.format(path, size, with_tabs, [weak = weak_from_this(), version = document.version(), done = std::move(done)](Edits edits) {
        const auto self = weak.lock();
        // Somebody typed in the meantime: these places are not right any more.
        const bool good = self && self->document.version() == version && !edits.empty();
        if (good) self->view.apply(edits);
        done(good);
    });
}

} // namespace guoi::lsp
