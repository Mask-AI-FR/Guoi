// Ctrl+S, from the wish to the bytes on disk: a name for a new text, tidying
// up when the settings say so, and a question when something is in the way.
// Whatever goes wrong, the text stays open and counts as unsaved.
#pragma once

#include "look/widgets.hpp"
#include "window/lifetime.hpp"
#include "window/text_file.hpp"
#include "window/write_text.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace guoi::window {

class Saver {
public:
    struct Hooks {
        std::function<void(look::Question)> ask;
        std::function<void(std::string words, bool problem)> say;
        // Asks where a text should go. Does not call back when nobody answers.
        std::function<void(TextFile&, std::function<void(const std::string& path)>)> choose_place;
        // Before a text gets a new path: another tab may show that file.
        std::function<void(TextFile&, const std::string& path)> placed;
        std::function<void(TextFile&)> compare; // with what is on disk
        std::function<void(TextFile&)> saved;
    };
    // Runs once with the result, or never when a question was not answered.
    using Then = std::function<void(bool saved)>;

    explicit Saver(Hooks hooks) : m_hooks(std::move(hooks)) {}

    void save(TextFile& file, Then then = {});
    void save_as(TextFile& file, Then then = {});
    // One after the other. Stops at the first that does not work.
    void save_all(const std::vector<TextFile*>& files, Then then = {});
    // True when all that was typed so far reaches the disk without another key.
    [[nodiscard]] bool on_its_way(const TextFile& file) const;
    // For such a text: says how that ends.
    void when_written(const TextFile& file, Then then);

private:
    using File = std::weak_ptr<TextFile>; // it can be closed while we wait
    [[nodiscard]] bool tidying(const TextFile& file) const;
    void tidy(TextFile& file, Then then);
    void trim(TextFile& file);
    void write(TextFile& file, WriteJob job, Then then);
    void written(const File& file, const WriteJob& job, const Written& result, const Then& then);
    void ask_which(TextFile& file, const WriteJob& job, const Then& then);
    void ask_about_signs(TextFile& file, const WriteJob& job, int lost, const Then& then);
    void take_from_disk(const File& file, const Then& then);
    void next_in_line(TextFile& file);
    [[nodiscard]] Then shared_answer(const TextFile& file, const Then& then);

    struct Waiting {
        int number = 0; // of the text
        Then then;
    };
    [[nodiscard]] static std::vector<Then> taken(std::vector<Waiting>& line, int number);
    Hooks m_hooks;
    std::vector<int> m_tidying;      // numbers of texts that are written when that is done
    std::vector<Waiting> m_waiting;  // to save it once more
    std::vector<Waiting> m_watching; // only to hear how the write ends
    Lifetime m_lifetime;
};

} // namespace guoi::window
