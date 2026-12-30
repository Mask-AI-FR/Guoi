#include "syntax/reading.hpp"

#include <algorithm>
#include <chrono>
#include <utility>

namespace guoi::syntax {

namespace {

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

// How long the first colours may wait for the parser before a guess is shown.
constexpr milliseconds kFirstLook{25};
constexpr milliseconds kNextLook{60};

constexpr int kBatch = 400;
// The window hears about lines nobody sees only now and then.
constexpr int kBatchesTogether = 12;
// A guess starts at a line without indentation at most this far up.
constexpr int kGuessAbove = 300;

class Job {
public:
    Job(Round round, Reader& reader, Shared& shared, const Results& results)
        : m_round(std::move(round)), m_reader(reader), m_shared(shared), m_results(results) {}

    Left run() {
        if (m_round.fresh) m_reader.forget();
        else m_reader.follow(m_round.changes);
        if (!read()) return {};
        m_results.tree(m_reader.tree());
        plan();
        // First what is on the screen, then the shape of the file, then what
        // people may scroll to. The first step is always done: with it every
        // round brings the screen up to date, however fast somebody types.
        paint(1);
        if (m_round.outline) {
            if (auto found = m_reader.outline([this] { return stop(); })) {
                m_results.outline(std::move(*found));
                m_round.outline = false;
            }
        }
        while (!m_round.todo.empty() && !stop()) paint(kBatchesTogether);
        return {std::move(m_round.todo), m_round.outline};
    }

private:
    [[nodiscard]] bool stop() const { return m_shared.gone || m_shared.newer; }

    bool read() {
        const Pause too_long = after_work(kPatience);
        Clock::time_point look = Clock::now() + kFirstLook;
        const Pause pause = [&] { return m_shared.gone || Clock::now() >= look; };
        while (!m_reader.read(m_round.text, pause)) {
            if (m_shared.gone) return false;
            if (too_long()) {
                m_reader.give_up(); // simple colours are better than none
                break;
            }
            guess();
            look = Clock::now() + kNextLook;
        }
        return true;
    }

    // While the parser is still on its way: read only the part on the screen.
    // Wrong when that part lies inside a long comment or text, which is rare,
    // and right again as soon as the parser is done.
    void guess() {
        const Lines lines = asked();
        if (lines.empty() || lines == m_guessed) return;
        m_guessed = lines;
        const text::Text& text = m_round.text;
        int from = lines.first;
        for (const int top = std::max(0, from - kGuessAbove); from > top; --from) {
            const std::string_view start = text.block_at(text.line_start(from));
            const char first = start.empty() ? '\n' : start.front();
            if (first != ' ' && first != '\t' && first != '\n' && first != '}') break;
        }
        const std::string part = text.slice(text.line_start(from), text.line_end(lines.last - 1));
        auto spans = colour(m_reader.language(), text::Text(part));
        spans.erase(spans.begin(), spans.begin() + (lines.first - from));
        std::vector<Rows> rows;
        rows.push_back({lines.first, std::move(spans)});
        m_results.rows(std::move(rows));
    }

    [[nodiscard]] Lines asked() const {
        return common({m_shared.asked_first, m_shared.asked_last}, {0, m_round.text.line_count()});
    }

    void plan() {
        LineSet changed = m_reader.take_changed();
        const int count = m_round.text.line_count();
        if (count > kWholeFile) {
            const Lines near{m_round.centre - kNear, m_round.centre + kNear};
            LineSet far = changed;
            far.remove(near);
            changed = changed.inside(near);
            if (!far.empty()) m_results.forget(std::move(far));
        }
        m_round.todo.add(changed);
        m_round.todo = m_round.todo.inside({0, count});
    }

    void paint(int batches) {
        std::vector<Rows> rows;
        for (int i = 0; i < batches && !m_round.todo.empty(); ++i) {
            if (i > 0 && stop()) break;
            const Lines batch = m_round.todo.nearest(m_round.centre, kBatch);
            rows.push_back(m_reader.paint(batch));
            m_round.todo.remove(batch);
        }
        if (!rows.empty()) m_results.rows(std::move(rows));
    }

    Round m_round;
    Reader& m_reader;
    Shared& m_shared;
    const Results& m_results;
    Lines m_guessed;
};

} // namespace

Left run(Round round, Reader& reader, Shared& shared, const Results& results) {
    return Job(std::move(round), reader, shared, results).run();
}

} // namespace guoi::syntax
