#include "window/saver.hpp"

#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "settings/settings.hpp"
#include "window/content.hpp"

#include <algorithm>
#include <filesystem>
#include <utility>

namespace guoi::window {

namespace {

std::string name_of(const std::string& path) { return std::filesystem::path(path).filename().string(); }

void tell(const Saver::Then& then, bool saved) {
    if (then) then(saved);
}

WriteJob job_for(const TextFile& file, const std::string& path) { return {path, file.text(), file.format(), file.stamp()}; }

} // namespace

void Saver::save(TextFile& file, Then then) {
    if (file.path().empty()) return save_as(file, std::move(then));
    // One after the other: the second would take what the first one wrote for
    // the work of another program, and ask about it.
    if (file.writing() || tidying(file)) return m_waiting.push_back({file.number(), std::move(then)});
    // A file that was only begun has nothing to lose, but it is not there yet.
    const bool is_on_disk = file.stamp() != 0;
    if (!file.unsaved() && is_on_disk) return tell(then, true);
    tidy(file, std::move(then));
}

void Saver::save_as(TextFile& file, Then then) {
    m_hooks.choose_place(file, m_lifetime.guard([this, file = file.weak_from_this(), then = std::move(then)](const std::string& path) {
        const auto open = file.lock();
        if (!open) return;
        WriteJob job = job_for(*open, path);
        // The dialog asked already when there is a file with this name.
        job.over_changes = true;
        write(*open, std::move(job), then);
    }));
}

void Saver::save_all(const std::vector<TextFile*>& files, Then then) {
    std::vector<File> left;
    for (TextFile* file : files) {
        if (file->unsaved()) left.push_back(file->weak_from_this());
    }
    if (left.empty()) return tell(then, true);
    // Each save starts the next one, so two questions never come at once.
    auto next = std::make_shared<std::function<void(std::size_t)>>();
    *next = [this, left, then, next = std::weak_ptr(next)](std::size_t at) {
        while (at < left.size() && left[at].expired()) ++at;
        if (at == left.size()) return tell(then, true);
        save(*left[at].lock(), [again = next.lock(), then, at](bool saved) { saved ? (*again)(at + 1) : tell(then, false); });
    };
    (*next)(0);
}

// A text that is still being tidied up is written as it is at the end of that.
bool Saver::on_its_way(const TextFile& file) const { return tidying(file) || (file.writing() && !file.typed_since_try()); }

void Saver::when_written(const TextFile& file, Then then) { m_watching.push_back({file.number(), std::move(then)}); }

// ── Before writing ─────────────────────────────────────────────────────────

bool Saver::tidying(const TextFile& file) const { return std::ranges::find(m_tidying, file.number()) != m_tidying.end(); }

// The smart help answers once in any case, at the latest after some seconds and
// then without a change: a server that hangs does not keep a text from the disk.
void Saver::tidy(TextFile& file, Then then) {
    auto go_on = m_lifetime.guard([this, file = file.weak_from_this(), number = file.number(), then = std::move(then)] {
        std::erase(m_tidying, number);
        const auto open = file.lock();
        if (!open) return;
        if (settings::current().trim_on_save) trim(*open);
        write(*open, job_for(*open, open->path()), then);
    });
    m_tidying.push_back(file.number());
    if (settings::current().format_on_save) file.help().format(file.indent().size, file.indent().tabs, go_on);
    else go_on();
}

void Saver::trim(TextFile& file) {
    const TextEdits edits = trim_ends(file.text(), file.view().caret());
    if (!edits.empty()) file.view().apply(edits);
}

// ── Writing ────────────────────────────────────────────────────────────────

void Saver::write(TextFile& file, WriteJob job, Then then) {
    // What counts as saved from here on has to be what goes to the disk: words
    // may have been typed between Ctrl+S and the answer to a question.
    job.text = file.text();
    file.begin_write();
    platform::in_background([job] { return write_text(job); },
                            m_lifetime.guard([this, file = file.weak_from_this(), number = file.number(), job, then = std::move(then)](const Written& result) {
                                written(file, job, result, then);
                                for (const Then& watching : taken(m_watching, number)) watching(result.outcome == Written::Outcome::done);
                            }));
}

void Saver::written(const File& file, const WriteJob& job, const Written& result, const Then& then) {
    const auto open = file.lock();
    if (!open) {
        // Closed while it was written. The text is safe on disk, or it is not.
        if (result.outcome != Written::Outcome::done) m_hooks.say("Could not save " + name_of(job.path) + ". " + result.reason, true);
        return tell(then, result.outcome == Written::Outcome::done);
    }
    if (result.outcome != Written::Outcome::done) open->could_not_write();
    switch (result.outcome) {
    case Written::Outcome::done:
        if (job.path != open->path()) {
            m_hooks.placed(*open, job.path);
            open->set_path(job.path);
        }
        open->wrote(result.stamp);
        m_hooks.saved(*open);
        tell(then, true);
        return next_in_line(*open);
    case Written::Outcome::changed_on_disk: return ask_which(*open, job, shared_answer(*open, then));
    case Written::Outcome::signs_missing: return ask_about_signs(*open, job, result.lost, shared_answer(*open, then));
    case Written::Outcome::failed:
        m_hooks.say("Could not save " + name_of(job.path) + ". " + result.reason, true);
        tell(then, false);
        return next_in_line(*open);
    }
}

// Ctrl+S was pressed again while the text before was still being written.
void Saver::next_in_line(TextFile& file) {
    const auto found = std::ranges::find(m_waiting, file.number(), &Waiting::number);
    if (found == m_waiting.end()) return;
    Then then = std::move(found->then);
    m_waiting.erase(found);
    save(file, std::move(then));
}

std::vector<Saver::Then> Saver::taken(std::vector<Waiting>& line, int number) {
    std::vector<Then> out;
    for (const Waiting& one : line) {
        if (one.number == number) out.push_back(one.then);
    }
    std::erase_if(line, [number](const Waiting& one) { return one.number == number; });
    return out;
}

// ── Questions ──────────────────────────────────────────────────────────────

// A question is asked once for everybody who waits for this text. When it is
// not answered nobody stays behind who would go on, and maybe close the window,
// at some later save.
Saver::Then Saver::shared_answer(const TextFile& file, const Then& then) {
    return [then, waiting = taken(m_waiting, file.number())](bool saved) {
        tell(then, saved);
        for (const Then& one : waiting) tell(one, saved);
    };
}

void Saver::ask_which(TextFile& file, const WriteJob& job, const Then& then) {
    const File weak = file.weak_from_this();
    look::Question question;
    question.title = name_of(job.path) + " changed on disk";
    question.body = "Another program wrote to this file after you opened it. Which text do you want to keep?";
    const auto keep_mine = m_lifetime.guard([this, weak, job, then] {
        WriteJob again = job;
        again.over_changes = true;
        if (const auto open = weak.lock()) write(*open, std::move(again), then);
    });
    const auto compare = m_lifetime.guard([this, weak] {
        if (const auto open = weak.lock()) m_hooks.compare(*open);
    });
    question.answers = {{.words = "Keep mine", .main = true, .click = keep_mine},
                        {.words = "Take the one on disk", .click = m_lifetime.guard([this, weak, then] { take_from_disk(weak, then); })},
                        {.words = "Compare", .click = compare}};
    m_hooks.ask(std::move(question));
}

void Saver::ask_about_signs(TextFile& file, const WriteJob& job, int lost, const Then& then) {
    const File weak = file.weak_from_this();
    look::Question question;
    question.title = "Save " + name_of(job.path) + " as UTF-8?";
    question.body = "This file is kept as " + std::string(text::name_of(job.format.encoding)) + ", which has no sign for " +
                    (lost == 1 ? "one character" : std::to_string(lost) + " characters") + " of this text.";
    const auto write_as = [this, weak, job, then](text::Format format, bool lose_signs) {
        const auto open = weak.lock();
        if (!open) return;
        open->set_format(format);
        WriteJob again = job;
        again.format = format;
        again.lose_signs = lose_signs;
        write(*open, std::move(again), then);
    };
    const text::Format utf8{text::Encoding::utf8, job.format.line_ending};
    question.answers = {{.words = "Save as UTF-8", .main = true, .click = m_lifetime.guard([write_as, utf8] { write_as(utf8, false); })},
                        {.words = "Put ? there", .click = m_lifetime.guard([write_as, job] { write_as(job.format, true); })},
                        {.words = "Cancel"}};
    m_hooks.ask(std::move(question));
}

void Saver::take_from_disk(const File& file, const Then& then) {
    const auto open = file.lock();
    if (!open) return;
    platform::in_background([path = open->path()] { return read_content(path, platform::kLargestFile); },
                            m_lifetime.guard([this, file, then](const Content& content) {
                                const auto still_open = file.lock();
                                const auto* text = std::get_if<TextContent>(&content);
                                if (still_open && text) {
                                    still_open->take_in(*text);
                                    m_hooks.saved(*still_open);
                                } else if (still_open) {
                                    m_hooks.say("Could not read " + name_of(still_open->path()) + " again", true);
                                }
                                tell(then, still_open && text);
                            }));
}

} // namespace guoi::window
