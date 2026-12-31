// The one field that finds everything: files, commands, functions, a line. It
// opens where the search box stands and lists what fits below it.
#pragma once

#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "lsp/servers.hpp"
#include "project/index.hpp"
#include "project/long_list.hpp"
#include "window/lifetime.hpp"
#include "window/palette_rows.hpp"
#include "window/text_file.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <string>
#include <vector>

namespace guoi::window {

class Palette {
public:
    struct Hooks {
        using Found = std::vector<project::Index::Found>;
        // Answers now or later, and maybe twice.
        std::function<void(const std::string& typed, int most, std::function<void(Found)>)> find;
        std::function<std::vector<std::string>()> lately; // files, without the one on screen
        std::function<std::string()> root;
        std::function<std::vector<keys::Command>()> commands;
        std::function<TextFile*()> text; // the one on screen
        std::function<void(const lsp::Place&)> open;
        std::function<void(const std::string& path)> open_file; // keeps its place in it
        std::function<void(const std::string& words)> search;   // in all files; empty without a folder
    };
    explicit Palette(Hooks hooks) : m_hooks(std::move(hooks)) {}

    // `start` is what stands in the field already: "", ">", "@" or ":".
    void open(const std::string& start = {});
    // Any other list to choose from; typing narrows it. `chosen` is highlighted
    // at the start, and `cancel` runs if the list closes without a choice.
    void choose(const std::string& title, std::vector<PaletteRow> rows, int chosen = 0, std::function<void()> cancel = {});
    void close();
    [[nodiscard]] bool is_open() const { return m_open; }

    // Over the window. `left` is where the search box begins.
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui, float left);

private:
    void show(const std::string& start, int chosen = 0);
    void typed(const std::string& text);
    void collect(int initial = 0);
    void collect_anything(const std::string& words);
    void found(int question, const std::string& words, const Hooks::Found& files);
    void set_rows(std::vector<PaletteRow> rows, int chosen = 0);
    void preview();
    void open_found(const std::string& path, const std::optional<text::Range>& at);
    [[nodiscard]] int row_around_caret() const;
    [[nodiscard]] std::string nothing_here() const;

    bool on_key(int key, int mods);
    void step(int by);
    void run(int row);

    [[nodiscard]] bamboo::Element text_field(bamboo::Ui& ui);
    [[nodiscard]] bamboo::Element rows_view(bamboo::Ui& ui, float most_height);
    [[nodiscard]] bamboo::Element row_view(bamboo::Ui& ui, int number);
    [[nodiscard]] static bamboo::Element signs_line();

    Hooks m_hooks;
    bool m_open = false;
    bool m_placed = false; // drawn once, and the field has the keyboard
    std::string m_text;
    std::string m_title;             // of a list to choose from
    std::vector<PaletteRow> m_given; // that list
    std::function<void()> m_cancel;  // undoes a live preview when closed without choosing
    std::vector<PaletteRow> m_rows;  // what is shown
    int m_chosen = 0;
    int m_question = 0;          // only the answer to the newest one counts
    bool m_waiting = false;      // for that answer
    bool m_enter_waits = false;  // Enter was pressed before it came
    bool m_reveal = false;
    look::PointerWatch m_pointer;
    project::LongList m_list{"palette rows"};
    Lifetime m_lifetime;
};

} // namespace guoi::window
