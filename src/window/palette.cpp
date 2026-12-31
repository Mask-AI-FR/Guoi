#include "window/palette.hpp"

#include "look/floating.hpp"
#include "look/keyboard.hpp"
#include "platform/tasks.hpp"
#include "window/place_text.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <utility>

namespace guoi::window {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr const char* kField = "palette";
constexpr float kWide = 560;
constexpr float kNarrow = 700; // a window below it has no room for anything useful beside the list
constexpr float kInside = 6;
constexpr float kFieldHeight = 29;
constexpr float kAway = 8;     // from the edges of the window
constexpr int kRowsShown = 13; // more than that nobody reads
constexpr int kFiles = 50;
constexpr std::size_t kLately = 12;

} // namespace

// ── Opening and closing ────────────────────────────────────────────────────

void Palette::open(const std::string& start) {
    if (const auto cancel = std::exchange(m_cancel, {})) cancel();
    m_title.clear();
    m_given.clear();
    show(start);
}

void Palette::choose(const std::string& title, std::vector<PaletteRow> rows, int chosen, std::function<void()> cancel) {
    if (const auto before = std::exchange(m_cancel, {})) before();
    m_title = title;
    m_given = std::move(rows);
    m_cancel = std::move(cancel);
    show({}, chosen);
}

void Palette::show(const std::string& start, int chosen) {
    m_open = true;
    m_placed = false;
    m_text = start;
    m_enter_waits = false;
    collect(chosen);
    look::hold_typing(); // Enter in one list can open the next one
    platform::repaint();
}

void Palette::close() {
    if (!m_open) return;
    m_open = false;
    ++m_question;
    m_rows.clear();
    const auto cancel = std::exchange(m_cancel, {});
    if (m_placed) look::give_keyboard_back();
    if (cancel) cancel();
    platform::repaint();
}

// ── What is listed ─────────────────────────────────────────────────────────

void Palette::typed(const std::string& text) {
    m_text = text;
    m_enter_waits = false;
    collect();
}

void Palette::collect(int initial) {
    ++m_question;
    m_waiting = false;
    const Typed wish = read_typed(m_text);
    if (!m_title.empty()) return set_rows(fitting_rows(m_text, m_given), m_text.empty() ? initial : 0);
    TextFile* file = m_hooks.text();
    const auto go = [file = file ? file->weak_from_this() : std::weak_ptr<TextFile>(), open = m_hooks.open](text::Range range) {
        const auto here = file.lock();
        if (!here) return;
        // Through open(), so that "back" leads to where somebody was.
        if (!here->path().empty()) return open({here->path(), range});
        here->go_to(range);
        here->focus();
    };
    switch (wish.looking) {
    case Looking::anything: return collect_anything(wish.words);
    case Looking::commands: return set_rows(command_rows(wish.words, m_hooks.commands(), 200));
    case Looking::functions:
        if (!file) return set_rows({});
        return set_rows(function_rows(wish.words, file->syntax().symbols(), go), wish.words.empty() ? row_around_caret() : 0);
    case Looking::line: return set_rows(file ? line_rows(wish.words, file->text().line_count(), go) : std::vector<PaletteRow>());
    }
}

void Palette::collect_anything(const std::string& words) {
    if (words.empty()) return set_rows(lately_rows(m_hooks.lately(), m_hooks.root(), kLately, m_hooks.open_file));
    // The rows of the question before stay until the answer is there: a list
    // that is empty for a moment would flicker with every letter.
    m_waiting = true;
    m_hooks.find(parse_place(words).path, kFiles, m_lifetime.guard([this, question = m_question, words](const Hooks::Found& files) {
        found(question, words, files);
    }));
}

void Palette::found(int question, const std::string& words, const Hooks::Found& files) {
    if (!m_open || question != m_question) return;
    const bool first_answer = std::exchange(m_waiting, false);
    std::vector<PaletteRow> rows;
    const std::optional<text::Range> at = parse_place(words).at;
    for (const project::Index::Found& file : files) {
        rows.push_back(found_row(file, [this, at](const std::string& path) { open_found(path, at); }));
    }
    for (PaletteRow& row : commands_beside_files(words, m_hooks.commands())) rows.push_back(std::move(row));
    if (m_hooks.search) {
        PaletteRow search;
        search.words = "Search “" + words + "” in all files";
        search.icon = "Search";
        search.run = [run = m_hooks.search, words] { run(words); };
        rows.push_back(std::move(search));
    }
    set_rows(std::move(rows), first_answer ? 0 : m_chosen);
    if (std::exchange(m_enter_waits, false)) run(m_chosen);
}

void Palette::open_found(const std::string& path, const std::optional<text::Range>& at) {
    if (at) m_hooks.open({path, *at});
    else m_hooks.open_file(path);
}

void Palette::set_rows(std::vector<PaletteRow> rows, int chosen) {
    m_rows = std::move(rows);
    m_chosen = std::clamp(chosen, 0, std::max(0, static_cast<int>(m_rows.size()) - 1));
    m_reveal = true;
    preview();
    platform::repaint();
}

void Palette::preview() {
    if (m_chosen >= 0 && m_chosen < static_cast<int>(m_rows.size())) {
        if (const auto& look = m_rows[static_cast<std::size_t>(m_chosen)].look) look();
    } else if (m_cancel) {
        m_cancel();
    }
}

int Palette::row_around_caret() const {
    TextFile* file = m_hooks.text();
    const int line = file->view().caret().line;
    int best = 0;
    const std::vector<syntax::Symbol>& symbols = file->syntax().symbols();
    for (std::size_t i = 0; i < symbols.size(); ++i) {
        if (symbols[i].first_line <= line && line <= symbols[i].last_line) best = static_cast<int>(i);
    }
    return best;
}

std::string Palette::nothing_here() const {
    if (m_waiting) return {};
    const Typed wish = read_typed(m_text);
    TextFile* file = m_hooks.text();
    if (!m_title.empty() || !wish.words.empty()) return wish.looking == Looking::line ? "This is not a line number" : "Nothing found";
    switch (wish.looking) {
    case Looking::anything: return "Type a few letters of a file, a command or some text";
    case Looking::functions: return file ? "There are no functions in this file" : "Open a file to see its functions";
    case Looking::line: return file ? "Type a line from 1 to " + std::to_string(file->text().line_count()) : "Open a file to go to one of its lines";
    case Looking::commands: break;
    }
    return "Nothing found";
}

// ── Keys ───────────────────────────────────────────────────────────────────

bool Palette::on_key(int key, int mods) {
    if (mods != 0) return false;
    switch (key) {
    case keys::kDown: return step(1), true;
    case keys::kUp: return step(-1), true;
    case keys::kPageDown: return step(static_cast<int>(m_list.rows_per_page())), true;
    case keys::kPageUp: return step(-static_cast<int>(m_list.rows_per_page())), true;
    case keys::kEnter:
    case keys::kNumberPadEnter:
        if (m_waiting) m_enter_waits = true;
        else run(m_chosen);
        return true;
    case keys::kEscape: return close(), true;
    case keys::kTab: return true; // the keyboard stays here
    default: return false;
    }
}

void Palette::step(int by) {
    const int count = static_cast<int>(m_rows.size());
    if (count == 0) return;
    // One step goes around at the ends, a page stops there.
    if (by == 1 || by == -1) m_chosen = (m_chosen + by + count) % count;
    else m_chosen = std::clamp(m_chosen + by, 0, count - 1);
    m_reveal = true;
    preview();
    platform::repaint();
}

void Palette::run(int row) {
    if (row < 0 || row >= static_cast<int>(m_rows.size())) return;
    const std::function<void()> what = m_rows[static_cast<std::size_t>(row)].run;
    // Closed first: what runs may open the next question, or move the keyboard.
    m_cancel = {};
    close();
    if (what) what();
}

// ── Drawing ────────────────────────────────────────────────────────────────

Element Palette::text_field(Ui& ui) {
    look::Field field;
    field.key = kField;
    field.value = m_text;
    field.hint = m_title.empty() ? "Find a file, some text, a command" : m_title;
    field.icon = "Search";
    field.height = kFieldHeight;
    field.change = [this](const std::string& text) { typed(text); };
    field.look_at_key = [this](int key, int mods) { return on_key(key, mods); };
    return look::field(ui, field);
}

Element Palette::row_view(Ui& ui, int number) {
    const PaletteRow& what = m_rows[static_cast<std::size_t>(number)];
    look::Row row;
    row.words = what.words;
    row.icon = what.icon;
    row.file = what.file;
    row.place = what.place;
    row.note = what.note;
    row.marks = what.marks;
    row.indent = 9 + static_cast<float>(what.depth) * 14;
    row.chosen = number == m_chosen;
    row.raised = true;
    row.click = [this, number] { run(number); };
    Element out = look::row(ui, row);
    return std::move(out.on_hover_enter([this, &ui, number] {
        if (!m_open || !m_pointer.moved(ui) || m_chosen == number) return;
        m_chosen = number;
        preview();
        platform::repaint();
    }));
}

Element Palette::rows_view(Ui& ui, float most_height) {
    const auto count = static_cast<float>(std::min(static_cast<int>(m_rows.size()), kRowsShown));
    const float height = std::min(count * look::kRow, most_height);
    if (m_reveal) {
        m_list.reveal(ui, static_cast<std::size_t>(m_chosen), m_rows.size());
        if (m_rows.size() <= 2 || m_list.rows_per_page() > 1 || height < 2 * look::kRow) m_reveal = false;
    }
    Element list = m_list.build(ui, m_rows.size(), [this, &ui](std::size_t number) { return row_view(ui, static_cast<int>(number)); });
    return div().flex_col().h(px(height)).shrink(0).child(std::move(list));
}

// The signs that lead further, for somebody who sees this for the first time.
Element Palette::signs_line() {
    Element out = div().flex_row().items_center().gap(6).px(9).h(px(26)).shrink(0);
    constexpr std::array<std::pair<const char*, const char*>, 3> kSigns = {{{">", "commands"}, {"@", "functions"}, {":", "a line"}}};
    for (const auto& [sign, words] : kSigns) {
        out.child(look::key_cap(sign, true));
        out.child(look::label(words, tokens().faint, look::kSmallText).pr(10));
    }
    return out;
}

Element Palette::build(Ui& ui, float left) {
    if (!std::exchange(m_placed, true)) {
        look::hold_keyboard();
        static_cast<void>(m_pointer.moved(ui)); // where it was when the list opened
        look::fill_field(ui, kField, m_text, m_text.size(), m_text.size());
    } else {
        look::keep_keyboard(ui, kField, [this, &ui] { look::fill_field(ui, kField, m_text, m_text.size(), m_text.size()); });
    }
    // The field covers the search box, as if the box itself had grown. In a
    // narrow window it grows over the whole width: to one side it would only
    // cut the name of the folder in half.
    const float width = ui.width() < kNarrow ? ui.width() - 2 * kAway : kWide;
    const float around = kInside + 1;
    const float top = (look::kTitleBar - kFieldHeight) / 2 - around;
    Element box = look::floating_box(width, 12).absolute().top(top).p(kInside).gap(kInside);
    box.left(std::clamp(left - around, kAway, std::max(kAway, ui.width() - width - kAway)));
    box.child(text_field(ui));
    const float room = ui.height() - top - kFieldHeight - 5 * kInside - look::kRow;
    if (!m_rows.empty()) {
        box.child(rows_view(ui, room));
    } else if (const std::string words = nothing_here(); !words.empty()) {
        box.child(div().flex_row().items_center().h(px(look::kRow)).px(9).child(look::label(words, tokens().soft)));
    }
    if (m_text.empty() && m_title.empty()) box.child(signs_line());
    Element out = look::catcher(ui.width(), ui.height());
    out.on_click([this] { close(); }).on_right_click([this](float, float) { close(); });
    return out.child(std::move(box));
}

} // namespace guoi::window
