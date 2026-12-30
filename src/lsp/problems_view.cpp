#include "lsp/problems_view.hpp"

#include "keys/keys.hpp"
#include "lsp/offers.hpp"
#include "lsp/problems_order.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "text/columns.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <limits>
#include <optional>
#include <set>
#include <utility>

namespace guoi::lsp {

namespace {

using bamboo::div;
using bamboo::Element;
using bamboo::px;
using bamboo::Ui;
using look::tokens;

constexpr std::string_view kList = "problems";
constexpr int kSpare = 12; // rows built above and below what is seen
constexpr float kIconPlace = 26;
constexpr float kWordsPlace = kIconPlace + 15 + 8;
constexpr float kLine = 17;            // of a message that takes more than one
constexpr int kMostLines = 3;          // the tip has all of it
constexpr std::size_t kMeasured = 300; // with more rows every message gets one line: measuring thousands would be felt
constexpr float kNumber = 11.5f;

struct Row {
    int file = 0;
    int mark = -1; // the file itself
    int lines = 1;
    float top = 0;

    [[nodiscard]] float height() const { return look::kRow + static_cast<float>(lines - 1) * kLine; }
};

std::string first_line_of(const std::string& message) { return message.substr(0, message.find('\n')); }

std::string all_of(const editor::Mark& mark) {
    const std::string origin = mark.source.empty() || mark.code.empty() ? mark.source + mark.code : mark.source + ", " + mark.code;
    return origin.empty() ? mark.message : mark.message + "\n" + origin;
}

bamboo::txt::Metrics measured(std::string_view words, float size, float width) {
    return bamboo::txt::api::measure(text::all_seen(words), size, width, look::kTextFont, bamboo::FontWeight::Regular, false);
}

} // namespace

struct ProblemsView::State : std::enable_shared_from_this<ProblemsView::State> {
    Servers& servers;
    std::string root;
    std::function<void(const Place&)> open;
    const syntax::Language* language = nullptr;

    std::uint64_t version = std::numeric_limits<std::uint64_t>::max(); // of the problems the rows are made from
    std::vector<FileProblems> files;
    int errors = 0;
    int warnings = 0;
    std::set<std::string> folded;
    std::vector<Row> rows;
    int cursor = 0;
    bamboo::Rect area;
    float bottom = 0;      // of the last row
    float number_room = 0; // for the longest line number

    State(Servers& s, std::string r, std::function<void(const Place&)> o) : servers(s), root(std::move(r)), open(std::move(o)) {}

    // ── what there is ───────────────────────────────────────────────────────
    void refresh() {
        if (std::exchange(version, servers.problems_version()) == servers.problems_version()) return;
        files = in_order(servers.problems());
        errors = warnings = 0;
        for (const FileProblems& file : files) {
            errors += file.errors;
            warnings += file.warnings;
        }
        make_rows();
    }

    void make_rows() {
        rows.clear();
        for (int i = 0; i < static_cast<int>(files.size()); ++i) {
            const FileProblems& file = files[static_cast<std::size_t>(i)];
            rows.push_back({i, -1});
            if (folded.contains(file.path)) continue;
            for (int mark = 0; mark < static_cast<int>(file.marks.size()); ++mark) rows.push_back({i, mark});
        }
        cursor = std::clamp(cursor, 0, std::max(0, static_cast<int>(rows.size()) - 1));
        place_rows();
    }

    // A side bar is narrow, so a message may take a few lines.
    void place_rows() {
        int longest = 0;
        for (const Row& row : rows) longest = std::max(longest, row.mark < 0 ? 0 : mark_of(row).range.start.line + 1);
        number_room = std::ceil(measured(std::to_string(longest), kNumber, 0).width) + 8;
        const float width = area.w - kWordsPlace - number_room - look::kRowRoom;
        const bool one_line = width <= 0 || rows.size() > kMeasured;
        bottom = 0;
        for (Row& row : rows) {
            row.lines = one_line || row.mark < 0 ? 1 : std::clamp(measured(first_line_of(mark_of(row).message), look::kTextSize, width).lines, 1, kMostLines);
            row.top = std::exchange(bottom, bottom + row.height());
        }
    }

    // The row at this height of the list, or the nearest one.
    [[nodiscard]] int row_at(float y) const {
        const auto after = std::upper_bound(rows.begin(), rows.end(), y, [](float height, const Row& row) { return height < row.top; });
        return std::max(0, static_cast<int>(after - rows.begin()) - 1);
    }

    [[nodiscard]] const FileProblems& file_of(const Row& row) const { return files[static_cast<std::size_t>(row.file)]; }
    [[nodiscard]] const editor::Mark& mark_of(const Row& row) const { return file_of(row).marks[static_cast<std::size_t>(row.mark)]; }

    // ── what one can do ─────────────────────────────────────────────────────
    void fold(int at, bool shut) {
        const std::string path = file_of(rows[static_cast<std::size_t>(at)]).path;
        if (shut) folded.insert(path);
        else folded.erase(path);
        make_rows();
        platform::repaint();
    }

    void press(int at) {
        if (at < 0 || at >= static_cast<int>(rows.size())) return;
        cursor = at;
        const Row row = rows[static_cast<std::size_t>(at)];
        const FileProblems& file = file_of(row);
        if (row.mark < 0) return fold(at, !folded.contains(file.path));
        open({file.path, mark_of(row).range});
    }

    void go(Ui& ui, int to) {
        cursor = std::clamp(to, 0, std::max(0, static_cast<int>(rows.size()) - 1));
        const Row& row = rows[static_cast<std::size_t>(cursor)];
        const float now = ui.scroll_offset(kList);
        if (row.top < now) ui.set_scroll_offset(kList, row.top);
        else if (row.top + row.height() > now + area.h) ui.set_scroll_offset(kList, row.top + row.height() - area.h);
        platform::repaint();
    }

    bool key(Ui& ui, int key, int mods) {
        if (key == keys::kTab && (mods & ~keys::kShift) == 0) return (look::next_control(ui, mods != 0), true);
        if (mods != 0 || rows.empty()) return false;
        const Row& row = rows[static_cast<std::size_t>(cursor)];
        const bool is_file = row.mark < 0;
        switch (key) {
        case keys::kUp: go(ui, cursor - 1); return true;
        case keys::kDown: go(ui, cursor + 1); return true;
        case keys::kPageUp: go(ui, std::min(cursor - 1, row_at(row.top - area.h + look::kRow))); return true;
        case keys::kPageDown: go(ui, std::max(cursor + 1, row_at(row.top + area.h - look::kRow))); return true;
        case keys::kHome: go(ui, 0); return true;
        case keys::kEnd: go(ui, static_cast<int>(rows.size())); return true;
        case keys::kEnter: case keys::kNumberPadEnter: case ' ': press(cursor); return true;
        case keys::kRight:
            if (is_file) fold(cursor, false);
            return true;
        case keys::kLeft: {
            while (rows[static_cast<std::size_t>(cursor)].mark >= 0) --cursor; // up to its file
            if (is_file) fold(cursor, true);
            go(ui, cursor);
            return true;
        }
        default: return false;
        }
    }

    // ── how it looks ────────────────────────────────────────────────────────
    Element file_row(Ui& ui, int at) {
        const FileProblems& file = file_of(rows[static_cast<std::size_t>(at)]);
        const std::filesystem::path path(file.path);
        const std::string folder = path.parent_path().string();
        const bool inside = !root.empty() && folder.starts_with(root + "/");
        look::Row row{.words = path.filename().string(), .file = path.filename().string()};
        row.icon = folded.contains(file.path) ? "ChevronRight" : "ChevronDown";
        row.place = inside ? folder.substr(root.size() + 1) : folder == root ? std::string() : folder;
        row.note = std::to_string(file.marks.size());
        row.strong = true;
        row.keyboard = at == cursor && ui.surface_focused(kList);
        row.click = [self = shared_from_this(), at] { self->press(at); };
        return look::row(ui, row);
    }

    Element mark_row(Ui& ui, int at) {
        const Row& what = rows[static_cast<std::size_t>(at)];
        const editor::Mark& mark = mark_of(what);
        look::Row row;
        row.keyboard = at == cursor && ui.surface_focused(kList);
        row.click = [self = shared_from_this(), at] { self->press(at); };
        Element out = look::row(ui, row);
        out.h(px(what.height()));
        const bool error = mark.level == editor::Mark::Level::error;
        const bool warning = mark.level == editor::Mark::Level::warning;
        const bamboo::Color colour = error ? tokens().error : warning ? tokens().warning : tokens().info;
        // Beside the first line, however many there are.
        const auto beside = [&out](float left, float width, Element inside) {
            out.child(div().absolute().left(left).top(0).w(px(width)).h(px(look::kRow)).flex_row().items_center().ignore_pointer().child(std::move(inside)));
        };
        beside(kIconPlace, 15, look::icon(error ? "AlertCircle" : warning ? "AlertTriangle" : "Info", 15, colour));
        const float end = area.w - look::kRowRoom - number_room;
        Element words = look::label(first_line_of(mark.message), tokens().soft).leading(kLine / look::kTextSize).line_clamp(what.lines);
        if (what.lines > 1) words.text_wrap(bamboo::TextWrap::Wrap);
        out.child(div().absolute().left(kWordsPlace).top((look::kRow - kLine) / 2).w(px(std::max(0.0f, end - kWordsPlace))).ignore_pointer().child(std::move(words)));
        beside(end, number_room, div().flex_row().grow().justify_end().child(look::label(std::to_string(mark.range.start.line + 1), tokens().faint, kNumber)));
        look::tip(ui, out, all_of(mark));
        return out;
    }

    Element list(Ui& ui) {
        const int all = static_cast<int>(rows.size());
        const float height = area.h > 0 ? area.h : ui.height();
        // Where this was scrolled to can be behind the end now: there were more problems.
        const float seen = std::min(ui.scroll_offset(kList), std::max(0.0f, bottom - height));
        const int first = std::max(0, row_at(seen) - kSpare);
        const int last = std::min(all, row_at(seen + height) + 1 + kSpare);
        Element shown = look::scroll_area(kList);
        // The lowest row there is, so never more is scrolled than what was built.
        shown.virtualized().virtual_row_height(look::kRow).virtual_overscan_rows(static_cast<float>(kSpare));
        const auto space = [](float room) { return div().h(px(room)).shrink(0); };
        shown.child(space(rows[static_cast<std::size_t>(first)].top));
        for (int at = first; at < last; ++at) shown.child(rows[static_cast<std::size_t>(at)].mark < 0 ? file_row(ui, at) : mark_row(ui, at));
        shown.child(space(last < all ? bottom - rows[static_cast<std::size_t>(last)].top : 0));

        Element out = look::bar_beside(std::move(shown)).key(kList).focusable();
        out.on_layout([weak = weak_from_this()](bamboo::Rect now) {
            const auto self = weak.lock();
            if (!self) return;
            const bool wider = self->area.w != now.w;
            const bool other = wider || self->area.h != now.h;
            self->area = now;
            if (wider) self->place_rows();
            if (other) platform::repaint(); // more may fit now
        });
        out.on_key([self = shared_from_this(), &ui](int key, int action, int mods) { return action != 0 && self->key(ui, key, mods); });
        return out;
    }

    // ── when nobody looks for problems ──────────────────────────────────────
    struct Absence {
        std::string words;
        std::string button;
    };
    [[nodiscard]] std::optional<Absence> absence() const {
        if (!language || language->id == syntax::plain_text().id) return std::nullopt;
        const Info info = servers.info(*language);
        const std::string& name = language->name;
        switch (info.state) {
        case lsp::State::ready: return std::nullopt;
        case lsp::State::none: return Absence{"Guoi cannot look for errors in " + name + ".", {}};
        case lsp::State::missing: return Absence{"There is no smart help for " + name + " yet, so errors in it are not found.", info.install.empty() ? "How to get it" : "Get smart help"};
        case lsp::State::installing: return Absence{"Smart help for " + name + " is being installed.", {}};
        case lsp::State::asks: return Absence{"Smart help for " + name + " waits for your yes.", "Start it"};
        case lsp::State::starting: return Absence{"Smart help for " + name + " is starting.", {}};
        case lsp::State::failed: return Absence{"Smart help for " + name + " stopped, so errors in it are not found.", "What happened"};
        case lsp::State::off: return Absence{"Smart help is turned off in the settings, so errors are not found.", {}};
        }
        return std::nullopt;
    }

    [[nodiscard]] look::Button button_for(const Absence& absent) const {
        return {.words = absent.button, .click = [this_one = &servers, spoken = language] { offer(*this_one, *spoken); }};
    }

    Element nothing(Ui& ui) const {
        const std::optional<Absence> absent = absence();
        if (!absent) return look::empty_state(ui, "CheckmarkCircle", language ? "No problems found" : "Errors and warnings in your code show up here");
        if (absent->button.empty()) return look::empty_state(ui, "Info", absent->words);
        return look::empty_state(ui, "Info", absent->words, button_for(*absent));
    }

    // Under a list with the problems of other languages.
    Element missing_line(Ui& ui, const Absence& absent) const {
        Element out = div().flex_col().items_start().gap(7).shrink(0).px(9).pt(9).pb(4);
        out.child(look::label(absent.words, tokens().soft, look::kSmallText).text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(1.4f));
        look::Button button = button_for(absent);
        button.small = true;
        if (!button.words.empty()) out.child(look::button(ui, button));
        return out;
    }
};

ProblemsView::ProblemsView(Servers& servers, std::string root, std::function<void(const Place&)> open)
    : m_state(std::make_shared<State>(servers, std::move(root), std::move(open))) {}

ProblemsView::~ProblemsView() = default;

void ProblemsView::show_language(const syntax::Language* language) { m_state->language = language; }

int ProblemsView::count() const {
    m_state->refresh();
    return m_state->errors + m_state->warnings;
}

Element ProblemsView::build(Ui& ui) {
    State& state = *m_state;
    state.refresh();
    if (state.rows.empty()) return state.nothing(ui);
    Element out = div().flex_col().grow().min_h(px(0));
    out.child(div().flex_row().items_center().h(px(look::kRow)).pl(9).shrink(0).child(look::label(counted_problems(state.errors, state.warnings), tokens().soft, look::kSmallText)));
    out.child(state.list(ui));
    const std::optional<State::Absence> absent = state.absence();
    if (absent) out.child(look::line_between()).child(state.missing_line(ui, *absent));
    return out;
}

} // namespace guoi::lsp
