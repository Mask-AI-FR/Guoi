#include "lsp/offers.hpp"

#include "look/widgets.hpp"

#include <set>
#include <utility>

namespace guoi::lsp {

namespace {

std::set<std::string>& refused() {
    static std::set<std::string> ids;
    return ids;
}

std::set<std::string>& troubles_seen() {
    static std::set<std::string> words;
    return words;
}

look::Button not_now(const std::string& id) {
    look::Button out{.words = "Not now"};
    out.click = [id] { refused().insert(id); };
    return out;
}

// "Get it with: gem install ruby-lsp" holds a command to copy.
std::string command_in(const std::string& sentence) {
    constexpr std::string_view kMark = " with: ";
    const std::size_t at = sentence.find(kMark);
    return at == std::string::npos ? std::string() : sentence.substr(at + kMark.size());
}

// Guoi cannot bring it itself: says what is missing, or who has it.
void say_what_is_missing(const Info& info, const std::string& language, bamboo::Ui* ui) {
    look::Question question;
    if (!info.needs.empty() && !info.install.empty()) {
        question.title = "Smart help for " + language + " needs " + info.needs;
        question.body = "It is not on this computer yet. Once it is there, Guoi can bring the rest.";
    } else {
        question.title = "Smart help for " + language + " is not here yet";
        question.body = (info.elsewhere.empty() ? info.server + " is not on this computer." : info.elsewhere) + "\n\nGuoi uses it once it is there.";
    }
    const std::string command = command_in(info.elsewhere);
    question.answers.push_back({.words = "Close", .main = true});
    question.answers.back().click = not_now(info.id).click;
    if (!command.empty() && ui) {
        look::Button copy{.words = "Copy the command"};
        copy.click = [command, ui] { ui->set_clipboard_text(command); };
        question.answers.push_back(std::move(copy));
    }
    look::ask(std::move(question));
}

} // namespace

bool was_refused(const Info& info) { return refused().contains(info.id); }

void ask_to_install(Servers& servers, const Info& info, const std::string& language, bamboo::Ui* ui) {
    if (info.install.empty() || !info.needs.empty()) return say_what_is_missing(info, language, ui);
    look::Question question;
    question.title = "Get smart help for " + language + "?";
    if (!info.detail.empty()) question.body = "The last try did not work. " + info.detail + "\n\n";
    question.body += "It finds errors, suggests names and explains code while you write.\n\nThis downloads " + info.install +
                     ", into Guoi's own folder. You can remove it in the settings.";
    if (!info.note.empty()) question.body += "\n\n" + info.note;
    look::Button yes{.words = info.detail.empty() ? "Install" : "Try again", .main = true};
    yes.click = servers.later([id = info.id](Servers& there) {
        refused().erase(id);
        there.install(id);
    });
    question.answers = {std::move(yes), not_now(info.id)};
    look::ask(std::move(question));
}

void ask_to_trust(Servers& servers, const Info& info, const std::string& language) {
    look::Question question;
    question.title = "Start smart help for " + language + " here?";
    question.body = "It runs " + info.runs + ".\n\nSay yes only when you trust the people who wrote this project. Guoi asks once for each folder.";
    if (!info.detail.empty()) question.body = info.detail + "\n\n" + question.body;
    look::Button yes{.words = "Start", .main = true};
    yes.click = servers.later([id = info.id](Servers& there) {
        refused().erase(id);
        there.trust_project(id);
    });
    question.answers = {std::move(yes), not_now(info.id)};
    look::ask(std::move(question));
}

void ask_to_start_again(Servers& servers, const syntax::Language& language, const Info& info) {
    look::Question question;
    question.title = "Smart help for " + language.name + " stopped";
    question.body = info.detail;
    look::Button again{.words = "Start again", .main = true};
    again.click = servers.later([&language](Servers& there) { there.restart(language); });
    question.answers = {std::move(again), look::Button{.words = "Close"}};
    look::ask(std::move(question));
}

bool trouble_is_new(const Info& info) { return !info.trouble.empty() && !troubles_seen().contains(info.id + info.trouble); }

void show_trouble(Servers& servers, const syntax::Language& language, const Info& info) {
    troubles_seen().insert(info.id + info.trouble);
    look::Question question;
    question.title = "Smart help for " + language.name + " reports a problem";
    question.body = info.trouble;
    look::Button again{.words = "Start again"};
    again.click = servers.later([&language](Servers& there) { there.restart(language); });
    question.answers = {look::Button{.words = "Close", .main = true}, std::move(again)};
    look::ask(std::move(question));
}

void offer(Servers& servers, const syntax::Language& language) {
    const Info info = servers.info(language);
    switch (info.state) {
    case State::ready: return;
    case State::none: return look::say("Guoi has no smart help for " + language.name);
    case State::off: return look::say("Smart help is turned off in the settings");
    case State::starting: return look::say("Smart help for " + language.name + " is still starting");
    case State::installing: return look::say("Smart help for " + language.name + " is being installed");
    case State::missing: return ask_to_install(servers, info, language.name);
    case State::asks: return ask_to_trust(servers, info, language.name);
    case State::failed: return ask_to_start_again(servers, language, info);
    }
}

} // namespace guoi::lsp
