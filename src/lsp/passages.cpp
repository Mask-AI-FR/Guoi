#include "lsp/passages.hpp"

#include "lsp/code_first.hpp"
#include "lsp/doc_comment.hpp"
#include "text/columns.hpp"

#include <bamboo/components/markdown/MarkdownApi.hpp>

#include <algorithm>
#include <cctype>

namespace guoi::lsp {

namespace {

namespace md = bamboo::markdown;
using Line = std::vector<Piece>;

// Nobody reads more in a card, and a server can send anything.
constexpr std::size_t kMostBytes = 64 * 1024;
constexpr std::size_t kMostPassages = 200;
constexpr int kMostCodeLines = 60;
constexpr int kDeepest = 4;

md::Options options() {
    md::Options out;
    // Only what Markdown itself has: "[[x]]", "$x$" and "#x" are code here.
    out.obsidian = out.math = out.frontmatter = out.emoji = false;
    out.containers = out.definitions = out.block_ids = out.heading_attributes = out.inline_footnotes = out.super_script = false;
    out.email_autolinks = false;
    out.max_depth = 12;
    out.max_blocks = 2000;
    out.max_inlines = 8000;
    return out;
}

// "ts", "C++" and "python3" as well as "typescript".
const syntax::Language& language_named(const std::string& info, const syntax::Language& usual) {
    std::string name = info.substr(0, info.find_first_of(" ,{\t"));
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (name.empty()) return usual;
    const syntax::Language& by_id = syntax::language_by_id(name);
    if (by_id.id == name) return by_id;
    for (const syntax::Language& language : syntax::languages()) {
        const bool same = std::any_of(language.endings.begin(), language.endings.end(), [&name](const std::string& ending) { return ending.size() == name.size() + 1 && ending.ends_with(name); });
        if (same || std::find(language.programs.begin(), language.programs.end(), name) != language.programs.end()) return language;
    }
    return syntax::plain_text();
}

std::string without_tabs(std::string words) {
    for (std::size_t at = words.find('\t'); at != std::string::npos; at = words.find('\t', at)) words.replace(at, 1, "    ");
    return words;
}

class Reader {
public:
    explicit Reader(const syntax::Language& language) : m_language(language) {}

    void read(const std::vector<md::Block>& blocks, int depth) {
        for (const md::Block& block : blocks) {
            if (m_out.size() >= kMostPassages) return;
            read(block, depth);
        }
    }
    std::vector<Passage> take() {
        while (!m_out.empty() && m_out.back().kind == Passage::Kind::line) m_out.pop_back();
        return std::move(m_out);
    }

private:
    void read(const md::Block& block, int depth) {
        using Kind = md::BlockKind;
        switch (block.kind) {
        case Kind::Paragraph: return add(depth < 0 ? Passage::Kind::text : Passage::Kind::item, block.inlines, depth);
        case Kind::Heading: return add(Passage::Kind::heading, block.inlines, depth);
        case Kind::ThematicBreak: return add_line();
        case Kind::CodeBlock: return add_code(block.text, language_named(block.info, m_language));
        case Kind::List: return read_list(block, depth + 1);
        case Kind::Table: return read_table(block);
        case Kind::Html: return add_html(block.text, depth);
        case Kind::Quote: case Kind::Callout: case Kind::Details: case Kind::Container:
            if (!block.inlines.empty()) add(Passage::Kind::heading, block.inlines, depth);
            return read(block.children, depth);
        default: return; // footnotes and the like say nothing without their document
        }
    }

    void read_list(const md::Block& list, int depth) {
        int number = list.start;
        for (const md::Block& item : list.children) {
            const std::size_t first = m_out.size();
            read(item.children, std::min(depth, kDeepest));
            const std::string mark = list.ordered ? std::to_string(number++) + "." : "•";
            if (m_out.size() > first && m_out[first].kind == Passage::Kind::item) m_out[first].mark = mark;
        }
    }

    // One line for each row; a card has no room for more.
    void read_table(const md::Block& table) {
        Passage out;
        for (const std::vector<md::TableCell>& row : table.rows) {
            Line line;
            for (const md::TableCell& cell : row) {
                const std::vector<Line> words = pieces(cell.content, &row == &table.rows.front() ? Piece::Look::strong : Piece::Look::plain);
                if (words.empty()) continue; // nothing is in this cell
                if (!line.empty()) line.push_back({"   "});
                line.insert(line.end(), words.front().begin(), words.front().end());
            }
            if (!line.empty()) out.lines.push_back(std::move(line));
        }
        if (!out.lines.empty()) m_out.push_back(std::move(out));
    }

    void add(Passage::Kind kind, const std::vector<md::Inline>& inlines, int depth) {
        Passage out;
        out.kind = kind;
        out.depth = std::max(0, depth);
        out.lines = pieces(inlines, kind == Passage::Kind::heading ? Piece::Look::strong : Piece::Look::plain);
        if (!out.lines.empty()) m_out.push_back(std::move(out));
    }

    // Two in a row, or one above everything, would part nothing.
    void add_line() {
        if (!m_out.empty() && m_out.back().kind != Passage::Kind::line) m_out.push_back({.kind = Passage::Kind::line, .lines = {}, .depth = 0, .mark = {}});
    }

    void add_html(const std::string& html, int depth) {
        std::string words;
        bool in_tag = false;
        for (const char c : html) {
            if (c == '<') in_tag = true;
            else if (c == '>') in_tag = false;
            else if (!in_tag) words += c == '\n' ? ' ' : c;
        }
        const md::Inline text{.kind = md::InlineKind::Text, .text = words, .href = {}, .title = {}, .children = {}, .range = {}};
        if (words.find_first_not_of(' ') != std::string::npos) add(depth < 0 ? Passage::Kind::text : Passage::Kind::item, {text}, depth);
    }

    void add_code(const std::string& code, const syntax::Language& language) {
        const std::size_t first = code.find_first_not_of('\n');
        if (first == std::string::npos) return;
        const text::Text text(without_tabs(code.substr(first, code.find_last_not_of(" \n\t") + 1 - first)));
        const std::vector<std::vector<syntax::Span>> colours = syntax::colour(language, text);
        Passage out;
        out.kind = Passage::Kind::code;
        for (int number = 0; number < text.line_count(); ++number) {
            if (number == kMostCodeLines) {
                out.lines.push_back({{"…", Piece::Look::code}});
                break;
            }
            const auto index = static_cast<std::size_t>(number);
            out.lines.push_back(coloured(text.line(number), index < colours.size() ? colours[index] : std::vector<syntax::Span>{}));
        }
        m_out.push_back(std::move(out));
    }

    static Line coloured(const std::string& line, const std::vector<syntax::Span>& spans) {
        Line out;
        std::size_t done = 0;
        const auto add = [&](std::size_t end, syntax::Kind kind) {
            if (end > done) out.push_back({text::all_seen(std::string_view(line).substr(done, end - done)), Piece::Look::code, kind});
            done = std::max(done, end);
        };
        for (const syntax::Span& span : spans) {
            const auto from = static_cast<std::size_t>(std::max(0, span.from));
            const auto to = std::min(static_cast<std::size_t>(std::max(0, span.to)), line.size());
            if (from >= to) continue;
            add(std::min(from, line.size()), syntax::Kind::plain);
            // A piece of code is not a whole file, so the parser often misses something: that is no error to show.
            add(to, span.kind == syntax::Kind::error ? syntax::Kind::plain : span.kind);
        }
        add(line.size(), syntax::Kind::plain);
        return out;
    }

    static std::vector<Line> pieces(const std::vector<md::Inline>& inlines, Piece::Look look) {
        std::vector<Line> out(1);
        collect(inlines, look, out);
        for (Line& line : out) trim(line);
        std::erase_if(out, [](const Line& line) { return line.empty(); });
        return out;
    }

    static void collect(const std::vector<md::Inline>& inlines, Piece::Look look, std::vector<Line>& out) {
        using Kind = md::InlineKind;
        for (const md::Inline& part : inlines) {
            switch (part.kind) {
            case Kind::Text: add_words(out.back(), part.text, look); break;
            case Kind::Code: case Kind::Kbd: case Kind::Math: add_words(out.back(), part.children.empty() ? part.text : md::plain_text(part.children), Piece::Look::code); break;
            case Kind::SoftBreak: add_words(out.back(), " ", look); break;
            case Kind::LineBreak: out.emplace_back(); break;
            case Kind::Strong: collect(part.children, Piece::Look::strong, out); break;
            case Kind::Emphasis: collect(part.children, look == Piece::Look::plain ? Piece::Look::emphasis : look, out); break;
            case Kind::Image: case Kind::Embed: case Kind::FootnoteRef: case Kind::Html: break;
            default: // a link and the like: its words
                if (part.children.empty()) add_words(out.back(), part.text, look);
                else collect(part.children, look, out);
            }
        }
    }

    static void add_words(Line& line, const std::string& words, Piece::Look look) {
        if (words.empty()) return;
        if (!line.empty() && line.back().look == look) line.back().words += text::all_seen(words);
        else line.push_back({text::all_seen(words), look});
    }

    static void trim(Line& line) {
        while (!line.empty()) {
            std::string& first = line.front().words;
            first.erase(0, std::min(first.find_first_not_of(' '), first.size()));
            if (!first.empty()) break;
            line.erase(line.begin());
        }
        while (!line.empty()) {
            std::string& last = line.back().words;
            last.erase(last.find_last_not_of(' ') + 1);
            if (!last.empty()) break;
            line.pop_back();
        }
    }

    const syntax::Language& m_language;
    std::vector<Passage> m_out;
};

} // namespace

std::vector<Passage> read_passages(std::string_view markdown, const syntax::Language& language) {
    std::string_view part = markdown.substr(0, kMostBytes);
    if (part.size() < markdown.size()) part = part.substr(0, part.rfind('\n')); // no half sign at the end
    Reader reader(language);
    reader.read(md::parse(readable_comment(std::string(part), language), options()).blocks, -1);
    return code_first(reader.take());
}

} // namespace guoi::lsp
