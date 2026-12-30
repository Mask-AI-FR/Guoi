#include "window/runner.hpp"

#include "platform/files.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <filesystem>
#include <system_error>
#include <utility>

namespace guoi::window {

namespace {

constexpr const char* kTab = "Run";

const RunGuess* for_open_file(const std::vector<RunGuess>& guesses) {
    const auto found = std::ranges::find_if(guesses, &RunGuess::open_file);
    return found == guesses.end() ? nullptr : &*found;
}

std::filesystem::path build_folder() { return platform::cache_folder() / "run"; }

} // namespace

bool Runner::running() const { return m_workspace().parts().terminals->running(kTab); }

std::string Runner::tip() const {
    if (running()) return "Stop it";
    const RunChoice& choice = m_workspace().run_choice();
    if (choice.open_file) return "Run the file on screen";
    return choice.command.empty() ? "Run this project" : choice.command;
}

void Runner::start() {
    if (!running()) start_chosen();
}

void Runner::start_chosen() {
    const RunChoice& choice = m_workspace().run_choice();
    if (choice.open_file) return start_open_file();
    if (!choice.command.empty()) return launch(choice.command);
    guess([this](const Guesses& guesses) { ask(guesses); });
}

void Runner::stop() {
    if (running()) m_workspace().parts().terminals->stop(kTab);
}

void Runner::ended(int code) {
    platform::repaint();
    // With the terminal open everybody sees it there.
    if (m_workspace().layout().terminal) return;
    if (code == 0) look::say("It ran to the end");
    else look::say("It stopped with an error (" + std::to_string(code) + "). The terminal shows what it said.", true);
}

void Runner::guess(const std::function<void(const Guesses&)>& then) {
    Workspace& workspace = m_workspace();
    TextFile* file = workspace.files().current_text();
    platform::in_background(
        [root = workspace.root(), path = file ? file->path() : std::string()] {
            // A program made from one file needs a place outside the project.
            // Without it the compiler says so in the terminal.
            std::error_code ignored;
            std::filesystem::create_directories(build_folder(), ignored);
            return guess_run(root, path, build_folder().string());
        },
        m_lifetime.guard(then));
}

void Runner::start_open_file() {
    TextFile* file = m_workspace().files().current_text();
    if (file && file->path().empty()) {
        // It needs a name first: the program that starts it reads it from disk.
        return m_workspace().saver().save(*file, m_lifetime.guard([this](bool saved) {
            if (saved) start_open_file();
        }));
    }
    guess([this](const Guesses& guesses) {
        if (const RunGuess* found = for_open_file(guesses)) return launch(found->command);
        look::say("Guoi does not know how to run this kind of file. The arrow beside Run lets you write a command.", true);
    });
}

void Runner::ask(const Guesses& guesses) {
    const RunGuess best = guesses.empty() ? RunGuess{} : guesses.front();
    look::Question question;
    question.title = "What should Run start?";
    question.body = "It runs in the terminal each time you press Run.";
    if (guesses.empty()) question.body = "Write the command that starts this project. " + question.body;
    else if (best.open_file) question.body = "This starts the file on screen. " + question.body;
    else if (!best.from.empty()) question.body = "Guoi found this in " + best.from + ". " + question.body;
    question.wants_text = true;
    question.text = best.command;
    question.hint = "npm run dev";
    const auto run = m_lifetime.guard([this, best] {
        const std::string command = look::answer_text();
        if (command.empty()) return;
        if (best.open_file && command == best.command) choose({{}, true});
        else choose({command, false});
    });
    question.answers = {{.words = "Run", .icon = "Play", .main = true, .click = run}, {.words = "Cancel"}};
    look::ask(std::move(question));
}

void Runner::choose(RunChoice choice) {
    m_workspace().choose_run(std::move(choice));
    start_chosen(); // another one may run: it makes place
}

void Runner::launch(const std::string& command) {
    std::vector<TextFile*> files;
    for (TextFile* file : m_workspace().files().texts()) {
        // New texts without a name do not belong to the project yet.
        if (!file->path().empty()) files.push_back(file);
    }
    m_workspace().saver().save_all(files, m_lifetime.guard([this, command](bool saved) {
        if (!saved) return;
        Workspace& workspace = m_workspace();
        workspace.layout().terminal = true;
        workspace.parts().terminals->run(kTab, command);
        platform::repaint();
    }));
}

void Runner::open_menu(float right, float y) {
    guess([this, right, y](const Guesses& guesses) { show_menu(right, y, guesses); });
}

void Runner::show_menu(float right, float y, const Guesses& guesses) {
    const RunChoice& now = m_workspace().run_choice();
    std::vector<look::MenuItem> items;
    const auto known = [&guesses](const std::string& command) {
        return std::ranges::any_of(guesses, [&](const RunGuess& guess) { return !guess.open_file && guess.command == command; });
    };
    if (!now.command.empty() && !known(now.command)) {
        items.push_back({.words = now.command,
                         .icon = "Play",
                         .run = m_lifetime.guard([this, command = now.command] { choose({command, false}); }),
                         .on = !now.open_file});
    }
    for (const RunGuess& guess : guesses) {
        if (guess.open_file) continue;
        items.push_back({.words = guess.command,
                         .icon = "Play",
                         .run = m_lifetime.guard([this, command = guess.command] { choose({command, false}); }),
                         .on = !now.open_file && guess.command == now.command});
    }
    if (const RunGuess* file = for_open_file(guesses); file || now.open_file) {
        if (!items.empty()) items.push_back({});
        items.push_back({.words = "The file on screen", .icon = "File", .run = m_lifetime.guard([this] { choose({{}, true}); }), .on = now.open_file});
    }
    if (!items.empty()) items.push_back({});
    const RunGuess start_with{now.command, {}, false};
    items.push_back({.words = "Another command", .icon = "Pencil", .run = m_lifetime.guard([this, start_with] {
        ask(start_with.command.empty() ? Guesses{} : Guesses{start_with});
    })});
    look::open_menu_ending_at(right, y, std::move(items));
}

} // namespace guoi::window
