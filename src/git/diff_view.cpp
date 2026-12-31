#include "git/diff_view.hpp"

#include "git/comparison.hpp"
#include "git/diff_bar.hpp"
#include "git/diff_lines.hpp"
#include "git/diff_rows.hpp"
#include "git/message_page.hpp"
#include "git/plain_words.hpp"
#include "git/undo_question.hpp"
#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "settings/settings.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <set>
#include <utility>

namespace guoi::git {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr float kSlow = 0.4f;         // seconds after which waiting is worth a word
constexpr float kRoomForTwo = 1100;   // pixels from which on two columns are easier to read than one
constexpr float kSideways = 45;       // pixels for one turn of the wheel or one arrow key

// Who prefers one column wants it for the next file too, and after a restart.
bool two_columns_wanted() { return settings::remembered().changes_side_by_side; }
void want_two_columns(bool wanted) {
    if (two_columns_wanted() == wanted) return;
    settings::remembered().changes_side_by_side = wanted;
    settings::save_remembered();
}

bool is_picture(const std::string& path) {
    std::string ending = std::filesystem::path(path).extension().string();
    std::transform(ending.begin(), ending.end(), ending.begin(), [](unsigned char sign) { return static_cast<char>(std::tolower(sign)); });
    constexpr std::array<std::string_view, 9> kEndings = {".png", ".jpg", ".jpeg", ".gif", ".webp", ".bmp", ".ico", ".avif", ".tiff"};
    return std::find(kEndings.begin(), kEndings.end(), ending) != kEndings.end();
}

} // namespace

struct DiffView::State : std::enable_shared_from_this<DiffView::State> {
    std::shared_ptr<Repository> repository; // nothing for two given texts
    std::string path;
    std::function<void(const std::string&, int)> open;
    std::string before_name;
    std::string now_name;

    std::shared_ptr<const Comparison> comparison;
    std::shared_ptr<const Colours> colours;
    std::vector<Row> rows;
    bool side_by_side = false; // what kind of rows these are
    std::set<int> opened;    // see rows_of()
    std::string read_commit; // the commit the old text comes from
    int asked = 0;           // comparisons so far; only the answer to the newest counts
    bool reading = false;
    bool again = false;
    bool slow = false;

    Ui* window = nullptr; // the one this is drawn in, for commands
    float font_size = 12.5f;
    bamboo::Rect area;
    bool wants_keyboard = false;
    int at_change = -1;  // the row the keys went to last
    int top_line = -1;   // the old line to keep at the top when new rows come
    float top_part = 0;  // and how much of it was scrolled away
    bool keep_top = false;

    [[nodiscard]] std::string key() const { return "diff:" + path; }
    [[nodiscard]] const FileChange* change() const { return repository ? repository->change_of(path) : nullptr; }
    [[nodiscard]] float row_height() const { return diff_row_height(font_size); }
    [[nodiscard]] float y_of(int row) const { return kDiffTop + static_cast<float>(row) * row_height(); }
    [[nodiscard]] float height() const { return area.h - (side_by_side ? kColumnNames : 0); } // of the lines
    [[nodiscard]] bool fits() const { return y_of(static_cast<int>(rows.size())) + kDiffBottom <= height(); }
    // Not for a file that is new or gone: one half would be empty.
    [[nodiscard]] bool room_for_two() const { return area.w >= kRoomForTwo && comparison->versions.was_there && comparison->versions.is_there; }

    void read() {
        if (reading) {
            again = true;
            return;
        }
        reading = true;
        read_commit = repository->status().commit;
        platform::after(kSlow, [weak = weak_from_this()] {
            const auto self = weak.lock();
            if (!self || self->comparison) return;
            self->slow = true;
            platform::repaint();
        });
        repository->versions(path, [weak = weak_from_this()](Versions versions) {
            if (const auto self = weak.lock()) self->work_out(std::move(versions));
        });
    }

    void work_out(Versions versions) {
        platform::in_background([versions = std::move(versions)]() mutable { return compare(std::move(versions)); },
                                [weak = weak_from_this(), number = ++asked](std::shared_ptr<const Comparison> fresh) {
                                    // Two big texts can take longer than two small ones asked for later.
                                    if (const auto self = weak.lock(); self && self->asked == number) self->take(std::move(fresh));
                                });
    }

    void take(std::shared_ptr<const Comparison> fresh) {
        reading = false;
        keep_top = comparison != nullptr;
        // The old colours fit the old lines only.
        const bool same = comparison && comparison->before_text == fresh->before_text && comparison->now_text == fresh->now_text;
        comparison = std::move(fresh);
        if (!same) colours = nullptr;
        make_rows();
        platform::repaint();
        if (!same) colour();
        if (std::exchange(again, false)) read();
    }

    void colour() {
        platform::in_background([comparison = comparison, path = path] { return colours_of(*comparison, path); },
                                [weak = weak_from_this(), comparison = comparison](std::shared_ptr<const Colours> fresh) {
                                    const auto self = weak.lock();
                                    if (!self || self->comparison != comparison) return;
                                    self->colours = std::move(fresh);
                                    platform::repaint();
                                });
    }

    void make_rows() {
        const Row current = at_change >= 0 ? rows[static_cast<std::size_t>(at_change)] : Row{};
        side_by_side = two_columns_wanted() && room_for_two();
        rows = side_by_side ? rows_side_by_side(*comparison, opened) : rows_of(*comparison, opened);
        if (at_change >= 0) at_change = find_change(rows, current);
    }

    void open_gap(const Row& gap) {
        opened.insert(gap.before);
        make_rows();
        platform::repaint();
    }

    void show_side_by_side(bool wanted) {
        want_two_columns(wanted);
        keep_top = true;
        make_rows();
        platform::repaint();
    }

    void lay_out(const bamboo::Rect& fresh) {
        if (area.w == fresh.w && area.h == fresh.h) return;
        area = fresh;
        const bool other_rows = comparison && side_by_side != (two_columns_wanted() && room_for_two());
        if (other_rows) show_side_by_side(two_columns_wanted());
        platform::repaint();
    }

    [[nodiscard]] DiffLines lines() const {
        return {.comparison = *comparison, .colours = colours.get(), .rows = rows, .side_by_side = side_by_side, .key = key(), .font_size = font_size, .width = area.w, .height = height(), .current = at_change};
    }

    // A touchpad goes both ways at once; a wheel needs Shift to go sideways.
    bool turn_wheel(Ui& ui, float dx, float dy) const {
        const bool shift = (ui.held_modifiers() & keys::kShift) != 0;
        const float sideways = shift && dx == 0 ? dy : dx;
        if (!comparison || sideways == 0 || (!shift && std::abs(dy) > std::abs(dx))) return false;
        return move_sideways(ui, lines(), -sideways * kSideways);
    }

    void remember_top(Ui& ui) {
        const float scrolled = ui.scroll_offset(key());
        const int row = static_cast<int>((scrolled - kDiffTop) / row_height());
        top_line = -1;
        for (int i = std::max(row, 0); i < static_cast<int>(rows.size()); ++i) {
            if (rows[static_cast<std::size_t>(i)].before < 0) continue;
            top_line = rows[static_cast<std::size_t>(i)].before;
            top_part = scrolled - y_of(i);
            return;
        }
    }

    void go_to_change(Ui& ui, int direction) {
        const float scrolled = ui.scroll_offset(key());
        const float at = at_change >= 0 ? y_of(at_change) : -1;
        const bool in_sight = at >= scrolled && at < scrolled + height();
        const int from = in_sight ? at_change : static_cast<int>((scrolled - kDiffTop) / row_height()) - (direction > 0 ? 1 : 0);
        const int next = direction > 0 ? next_change(rows, from) : previous_change(rows, from);
        if (next < 0) return;
        at_change = next;
        constexpr float kFromTop = 0.25f; // of the area: what comes before stays in sight
        if (y_of(next) < scrolled || y_of(next) + 3 * row_height() > scrolled + height()) ui.set_scroll_offset(key(), std::max(0.0f, y_of(next) - kFromTop * height()));
        platform::repaint();
    }

    void scroll(Ui& ui, float by) {
        ui.set_scroll_offset(key(), std::clamp(ui.scroll_offset(key()) + by, 0.0f, ui.scroll_max(key())));
        platform::repaint();
    }

    void open_here() const {
        if (!open || at_change < 0) return;
        for (std::size_t i = static_cast<std::size_t>(at_change); i < rows.size(); ++i) {
            if (rows[i].now >= 0) return open(path, rows[i].now);
        }
    }

    Element body(Ui& ui);
    DiffBar bar(Ui& ui);

    // 1 for the keys that go to the next change, -1 for those that go back, else 0.
    static int wanted_change(int pressed, int mods) {
        const bool alt = mods == keys::kAlt; // the same on a keyboard without F keys
        const bool f7 = pressed == keys::kF1 + 6;
        if ((f7 && mods == 0) || (alt && pressed == keys::kDown)) return 1;
        if ((f7 && mods == keys::kShift) || (alt && pressed == keys::kUp)) return -1;
        return 0;
    }

    bool press(Ui& ui, int pressed, int mods) {
        if (!comparison) return false;
        if (const int direction = wanted_change(pressed, mods); direction != 0) {
            go_to_change(ui, direction);
            return true;
        }
        if (mods != 0) return false;
        switch (pressed) {
        case keys::kDown: scroll(ui, row_height()); break;
        case keys::kUp: scroll(ui, -row_height()); break;
        case keys::kRight: move_sideways(ui, lines(), kSideways); break;
        case keys::kLeft: move_sideways(ui, lines(), -kSideways); break;
        case keys::kPageDown: scroll(ui, height() - row_height()); break;
        case keys::kPageUp: scroll(ui, row_height() - height()); break;
        case keys::kHome: scroll(ui, -ui.scroll_max(key())); break;
        case keys::kEnd: scroll(ui, ui.scroll_max(key())); break;
        case keys::kEnter: case keys::kNumberPadEnter: open_here(); break;
        default: return false;
        }
        return true;
    }
};

namespace {

// This project only remembers which version of the other one belongs to it.
std::string words_for_own_project(What what) {
    if (what == What::added) return "It is new here. Your commit keeps which version of it you use.";
    if (what == What::deleted) return "It was taken out of this one.";
    return "It stands at another commit than before. Open it to see its changes.";
}

// What to say when there are no lines to show.
Message message_for(const std::string& path, const Comparison& comparison, const FileChange* change) {
    const Versions& versions = comparison.versions;
    if (!versions.problem.empty()) return {"AlertTriangle", "This file cannot be compared", versions.problem};
    if (versions.too_big) return {"File", "This file is too big to compare here", "It has more than 24 MB."};
    if (versions.binary) {
        const std::string what = is_picture(path) ? "picture" : "file";
        const std::string news = !versions.was_there ? "This " + what + " is new" : !versions.is_there ? "This " + what + " was deleted" : "This " + what + " changed";
        return {"File", news, "It is not made of lines of text, so there is nothing to compare line by line."};
    }
    if (!versions.only.empty()) return {"Info", "No line changed", versions.only};
    const Message no_changes{"CheckmarkCircle", "No changes", "This file is as in your last commit."};
    if (!change) return no_changes;
    if (change->own_project) return {"Folder", "This folder is a project of its own", words_for_own_project(change->what)};
    if (change->what == What::renamed) return {"Pencil", "Only the name changed", "It was " + file_name(change->from) + " before."};
    if (!versions.was_there) return {"File", "This file is new and empty", {}};
    if (!versions.is_there) return {"File", "This empty file was deleted", {}};
    return no_changes;
}

} // namespace

DiffView::DiffView(std::shared_ptr<Repository> repository, std::string path, std::function<void(const std::string&, int)> open) : m_state(std::make_shared<State>()) {
    m_state->repository = std::move(repository);
    m_state->path = std::move(path);
    m_state->open = std::move(open);
    m_state->read();
}

DiffView::DiffView(std::string path, Versions versions, std::string before_name, std::string now_name) : m_state(std::make_shared<State>()) {
    m_state->path = std::move(path);
    m_state->before_name = std::move(before_name);
    m_state->now_name = std::move(now_name);
    m_state->work_out(std::move(versions));
}

DiffView::~DiffView() = default;

Element DiffView::State::body(Ui& ui) {
    if (!comparison) return slow ? message_page(ui, {.title = "Comparing"}) : div().grow();
    if (area.w <= 0) return div().grow(); // one frame, until it is known how much room there is
    if (comparison->blocks.empty()) return message_page(ui, message_for(path, *comparison, change()));
    if (std::exchange(keep_top, false) && top_line >= 0) {
        const auto row = std::find_if(rows.begin(), rows.end(), [this](const Row& one) { return one.before >= top_line; });
        if (row != rows.end()) ui.set_scroll_offset(key(), std::max(0.0f, y_of(static_cast<int>(row - rows.begin())) + top_part));
    }
    DiffLines shown = lines();
    if (open && comparison->versions.is_there) shown.go_to = [open = open, path = path](int line) { open(path, line); };
    shown.open_gap = [weak = weak_from_this()](const Row& gap) {
        if (const auto self = weak.lock()) self->open_gap(gap);
    };
    remember_top(ui);
    return diff_lines(ui, shown);
}

DiffBar DiffView::State::bar(Ui& ui) {
    DiffBar out{.path = path, .repository = repository.get(), .change = change(), .before_name = before_name, .now_name = now_name, .side_by_side = side_by_side};
    if (repository && out.change && !out.change->own_project) out.undo = [repository = repository, change = *out.change] { ask_to_undo(repository, change); };
    if (!comparison || comparison->blocks.empty() || area.h <= 0) return out;
    const auto weak = weak_from_this();
    if (!fits()) out.step = [&ui, weak](int direction) {
        if (const auto self = weak.lock()) self->go_to_change(ui, direction);
    };
    if (room_for_two()) out.show_side_by_side = [weak](bool wanted) {
        if (const auto self = weak.lock()) self->show_side_by_side(wanted);
    };
    return out;
}

void DiffView::refresh() {
    if (m_state->repository) m_state->read();
}

void DiffView::show(Versions versions) { m_state->work_out(std::move(versions)); }
const std::string& DiffView::path() const { return m_state->path; }
void DiffView::focus() { m_state->wants_keyboard = true; }
void DiffView::set_font_size(float size) { m_state->font_size = size; }

std::vector<keys::Command> DiffView::commands() {
    const auto state = m_state;
    const auto to = [state](int direction) { return [state, direction] { state->go_to_change(*state->window, direction); }; };
    const auto has_changes = [state] { return state->window && state->comparison && !state->comparison->blocks.empty(); };
    std::vector<keys::Command> out;
    out.push_back({.id = "difference.next", .title = "Next change", .chords = keys::chords({"F7"}), .run = to(1), .enabled = has_changes});
    out.push_back({.id = "difference.previous", .title = "Previous change", .chords = keys::chords({"Shift+F7"}), .run = to(-1), .enabled = has_changes});
    out.push_back({.id = "difference.columns", .title = "Changes side by side, or one below the other", .run = [state] { state->show_side_by_side(!state->side_by_side); },
                   .enabled = [state, has_changes] { return has_changes() && state->room_for_two(); }});
    return out;
}

bamboo::Element DiffView::build(bamboo::Ui& ui) {
    State& s = *m_state;
    s.window = &ui;
    // After a commit or a switch the old text is another one, though the file on
    // disk may be the same.
    if (s.repository && s.read_commit != s.repository->status().commit) s.read();
    if (std::exchange(s.wants_keyboard, false)) ui.request_focus(s.key());

    const DiffBar bar = s.bar(ui);
    // Never a height in percent here: beside a list that is longer than the window
    // it is as little as the bar above needs, and then no line of the file is seen.
    Element out = div().flex_col().grow().min_h(px(0)).bg(tokens().slab);
    // Of all this only the lines are text; code_of() asks for that icon.
    out.key(s.key()).focusable().cursor(bamboo::Cursor::Arrow).on_key([&ui, weak = std::weak_ptr(m_state)](int pressed, int action, int mods) {
        const auto self = weak.lock();
        return self && action != 0 && self->press(ui, pressed, mods);
    });
    out.on_wheel([&ui, weak = std::weak_ptr(m_state)](float dx, float dy) {
        const auto self = weak.lock();
        return self && self->turn_wheel(ui, dx, dy);
    });
    // Known before the texts are read, so that the first picture is the right one.
    Element body = div().flex_col().grow().min_h(px(0)).on_layout([weak = std::weak_ptr(m_state)](bamboo::Rect fresh) {
        if (const auto self = weak.lock()) self->lay_out(fresh);
    });
    if (s.side_by_side) body.child(column_names(bar));
    body.child(s.body(ui));
    out.child(diff_bar(ui, bar)).child(std::move(body));
    return out;
}

} // namespace guoi::git
