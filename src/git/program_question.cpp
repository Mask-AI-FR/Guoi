#include "git/program_question.hpp"

#include "git/plain_words.hpp"
#include "look/widgets.hpp"
#include "text/columns.hpp"

#include <algorithm>
#include <utility>

namespace guoi::git {

namespace {

// Whoever made the folder chose these names, and a very long one would push the
// answers off the screen.
std::string short_one(const std::string& name) {
    constexpr int kMost = 40;
    std::size_t end = 0;
    for (int letters = 0; end < name.size(); ++letters) {
        if (letters == kMost) return name.substr(0, end) + "\u2026";
        end += static_cast<std::size_t>(std::max(text::decode(name, end).bytes, 1));
    }
    return name;
}

// "a", "a and b", "a, b and c", "a, b, c and 2 more"
std::string listed(const std::vector<std::string>& names) {
    constexpr std::size_t kMost = 3;
    const std::size_t shown = std::min(names.size(), kMost);
    std::string out = short_one(names.front());
    for (std::size_t i = 1; i < shown; ++i) out += (i + 1 == names.size() ? " and " : ", ") + short_one(names[i]);
    return names.size() > shown ? out + " and " + std::to_string(names.size() - shown) + " more" : out;
}

// The folder has its name there: many can be open at once.
std::string what_would_start(const std::string& folder, const OwnPrograms& found) {
    if (found.names.empty()) return found.problem + ", so it cannot say what the folder " + folder + " tells Git to start.";
    const std::string out = "The folder " + folder + " tells Git to start " + listed(found.names) + ".";
    return found.problem.empty() ? out : out + " There may be more, because " + found.problem + ".";
}

} // namespace

void ask_about_programs(const std::string& folder, const OwnPrograms& found, const std::string& action, std::function<void()> go_on) {
    look::Question question;
    question.title = "Let this project run its own programs?";
    question.body = what_would_start(short_one(printable(folder)), found) + "\n\nSay yes only when you trust the people who wrote this project. Guoi asks once for each folder.";
    look::Button go{.words = action, .main = true, .click = std::move(go_on)};
    question.answers = {{.words = "Not now"}, std::move(go)};
    look::ask(std::move(question));
}

void say_yes_is_not_kept(const std::string& reason) { look::say("Guoi will ask again next time, because it could not save your answer: " + reason, true); }

} // namespace guoi::git
