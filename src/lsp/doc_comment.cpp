#include "lsp/doc_comment.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string_view>
#include <utility>

namespace guoi::lsp {

namespace {

constexpr std::string_view kLineEnd = "  "; // in Markdown: the next line begins below, not behind
constexpr std::string_view kFence = "```";
constexpr std::size_t kFullLine = 50; // a line this long may have ended only because there was no more room

struct Command {
    enum class Becomes : std::uint8_t { words, item, label, code, nothing };
    std::string_view name;
    Becomes becomes = Becomes::nothing;
    std::string_view label = {};
};

// At the beginning of a line.
constexpr std::array kCommands = {
    Command{"brief", Command::Becomes::words},
    Command{"short", Command::Becomes::words},
    Command{"details", Command::Becomes::words},
    Command{"remark", Command::Becomes::words},
    Command{"remarks", Command::Becomes::words},
    Command{"par", Command::Becomes::words},
    Command{"li", Command::Becomes::item},
    Command{"param", Command::Becomes::item},
    Command{"tparam", Command::Becomes::item},
    Command{"retval", Command::Becomes::item},
    Command{"return", Command::Becomes::label, "Returns: "},
    Command{"returns", Command::Becomes::label, "Returns: "},
    Command{"result", Command::Becomes::label, "Returns: "},
    Command{"throw", Command::Becomes::label, "Throws: "},
    Command{"throws", Command::Becomes::label, "Throws: "},
    Command{"exception", Command::Becomes::label, "Throws: "},
    Command{"pre", Command::Becomes::label, "Before: "},
    Command{"post", Command::Becomes::label, "Afterwards: "},
    Command{"note", Command::Becomes::label, "Note: "},
    Command{"warning", Command::Becomes::label, "Warning: "},
    Command{"attention", Command::Becomes::label, "Warning: "},
    Command{"deprecated", Command::Becomes::label, "Deprecated: "},
    Command{"since", Command::Becomes::label, "Since: "},
    Command{"see", Command::Becomes::label, "See: "},
    Command{"sa", Command::Becomes::label, "See: "},
    Command{"code", Command::Becomes::code},
    Command{"verbatim", Command::Becomes::code},
    Command{"ingroup"},
    Command{"defgroup"},
    Command{"addtogroup"},
    Command{"headerfile"},
    Command{"file"},
    Command{"class"},
    Command{"struct"},
    Command{"fn"},
    Command{"author"},
    Command{"authors"},
    Command{"date"},
    Command{"version"},
    Command{"copyright"},
};

// Tags of HTML that people write into comments. Their words stay.
constexpr std::array<std::string_view, 28> kTags = {"a", "b", "i", "u", "em", "strong", "code", "tt", "kbd", "p", "br", "hr", "ul", "ol",
                                                    "li", "dl", "dt", "dd", "sub", "sup", "pre", "span", "div", "table", "tr", "td", "th", "img"};

bool is_letter(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }
bool is_space(char c) { return c == ' ' || c == '\t'; }

std::string_view trimmed(std::string_view words) {
    while (!words.empty() && (is_space(words.front()) || words.front() == '\r')) words.remove_prefix(1);
    while (!words.empty() && (is_space(words.back()) || words.back() == '\r')) words.remove_suffix(1);
    return words;
}

std::string_view letters_at(std::string_view words, std::size_t at) {
    std::size_t end = at;
    while (end < words.size() && is_letter(words[end])) ++end;
    return words.substr(std::min(at, words.size()), end - std::min(at, end));
}

// How many signs begin a command here: "@", "\" and "\\", as Markdown writes one.
std::size_t command_sign(std::string_view words, std::size_t at) {
    if (at >= words.size()) return 0;
    if (words[at] == '@') return 1;
    if (words[at] != '\\') return 0;
    return at + 1 < words.size() && words[at + 1] == '\\' ? 2 : 1;
}

// Markdown puts "\" before signs that would mean something; in code it would be seen.
std::string without_escapes(std::string_view words) {
    std::string out;
    for (std::size_t at = 0; at < words.size(); ++at) {
        const bool escape = words[at] == '\\' && at + 1 < words.size() && std::ispunct(static_cast<unsigned char>(words[at + 1])) != 0;
        if (escape) ++at;
        out += words[at];
    }
    return out;
}

// Takes the first word off `words`.
std::string_view take_word(std::string_view& words) {
    words = trimmed(words);
    const std::size_t end = std::min(words.find_first_of(" \t"), words.size());
    const std::string_view out = words.substr(0, end);
    words = trimmed(words.substr(end));
    return out;
}

std::string as_code(std::string_view word) { return word.empty() ? std::string() : "`" + without_escapes(word) + "`"; }

// ── inside a line ───────────────────────────────────────────────────────────

// "\<a href="x">" and "\</a>": how long the tag is, 0 when it is none.
std::size_t tag_at(std::string_view words, std::size_t at) {
    if (!words.substr(at).starts_with("\\<")) return 0;
    const std::size_t name = at + (at + 2 < words.size() && words[at + 2] == '/' ? 3 : 2);
    const std::string_view letters = letters_at(words, name);
    const std::size_t next = name + letters.size();
    if (next >= words.size() || std::string_view("> /").find(words[next]) == std::string_view::npos) return 0;
    if (std::find(kTags.begin(), kTags.end(), letters) == kTags.end()) return 0;
    const std::size_t end = words.find('>', next);
    return end == std::string_view::npos ? 0 : end + 1 - at;
}

bool begins_word(std::string_view words, std::size_t at) { return at == 0 || is_space(words[at - 1]) || words[at - 1] == '('; }

// "%vector" only says that Doxygen must not make a link of the word. A short
// word may be a sign of printf: "%lld".
bool is_word_guard(std::string_view words, std::size_t at) {
    if (words[at] != '%' || !begins_word(words, at)) return false;
    const std::string_view word = letters_at(words, at + 1);
    const std::size_t end = at + 1 + word.size();
    const bool open = end < words.size() && (words[end] == '%' || words[end] == '{');
    return !open && (word.size() > 3 || word == "set" || word == "map");
}

// Commands that take the next word: as code, or with stress on it.
constexpr std::array<std::string_view, 5> kCodeCommands = {"c", "p", "a", "ref", "link"};
constexpr std::array<std::string_view, 3> kStressCommands = {"e", "em", "b"};

// "name," is "name", but "run()" keeps its brackets.
std::string_view without_stop(std::string_view word) {
    while (word.size() > 1 && std::string_view(".,;:!?)").find(word.back()) != std::string_view::npos && !word.ends_with("()")) word.remove_suffix(1);
    return word;
}

// "@c name", "@p name", "@a name": writes what they mean. How much was read, 0
// when there is no such command here.
std::size_t inline_command(std::string_view words, std::size_t at, std::string& out) {
    const std::size_t sign = command_sign(words, at);
    if (sign == 0 || !begins_word(words, at)) return 0;
    const std::string_view name = letters_at(words, at + sign);
    const std::size_t begin = at + sign + name.size();
    const bool code = std::find(kCodeCommands.begin(), kCodeCommands.end(), name) != kCodeCommands.end();
    const bool stressed = std::find(kStressCommands.begin(), kStressCommands.end(), name) != kStressCommands.end();
    if (name == "endlink") return begin - at;
    if ((!code && !stressed) || begin >= words.size() || words[begin] != ' ') return 0;
    const std::size_t end = std::min(words.find_first_of(" \t", begin + 1), words.size());
    const std::string_view word = without_stop(words.substr(begin + 1, end - begin - 1));
    if (word.empty()) return 0;
    out += code ? as_code(word) : "*" + std::string(word) + "*";
    return begin + 1 + word.size() - at;
}

std::string readable_line(std::string_view words) {
    std::string out;
    for (std::size_t at = 0; at < words.size();) {
        if (words[at] == '`') { // code stays as it is
            const std::size_t end = words.find('`', at + 1);
            const std::size_t next = end == std::string_view::npos ? words.size() : end + 1;
            out += words.substr(at, next - at);
            at = next;
        } else if (const std::size_t tag = tag_at(words, at); tag > 0) {
            at += tag;
        } else if (const std::size_t read = inline_command(words, at, out); read > 0) {
            at += read;
        } else if (is_word_guard(words, at)) {
            ++at;
        } else {
            out += words[at++];
        }
    }
    return out;
}

// ── line by line ────────────────────────────────────────────────────────────

// The writer had no more room, so the sentence goes on in the next line.
bool is_full(std::string_view words) { return words.size() >= kFullLine && std::string_view(".:;!?").find(words.back()) == std::string_view::npos; }

// The next line of the same sentence, and not a list, a table or a title.
bool goes_on(std::string_view words) {
    if (words.empty() || std::string_view("-*+|>#").find(words.front()) != std::string_view::npos) return false;
    const std::size_t digits = std::min(words.find_first_not_of("0123456789"), words.size());
    return digits == 0 || digits == words.size() || (words[digits] != '.' && words[digits] != ')');
}

class Rewriter {
public:
    void read(std::string_view line) {
        const std::string_view words = trimmed(line);
        if (m_example) return read_example(line, words);
        const bool was_full = std::exchange(m_full, is_full(words));
        if (words.starts_with(kFence)) m_code = !m_code;
        if (m_code || words.starts_with(kFence)) return write(line);
        const std::size_t sign = command_sign(words, 0);
        const std::string_view name = letters_at(words, sign);
        const auto* const command = std::find_if(kCommands.begin(), kCommands.end(), [name](const Command& one) { return one.name == name; });
        if (sign > 0 && command != kCommands.end()) return follow(*command, words.substr(sign + name.size()));
        if (words.empty()) m_list = false;
        if ((was_full || m_list) && goes_on(words)) return go_on(words);
        write(readable_line(line));
    }

    std::string take() {
        if (m_example) write(kFence); // cut off, or never closed
        return std::move(m_out);
    }

private:
    void write(std::string_view line) {
        if (!m_first) m_out += '\n';
        m_first = false;
        m_out += line;
    }

    // Behind the last line instead of below it.
    void go_on(std::string_view words) {
        while (m_out.ends_with(' ')) m_out.pop_back();
        write(readable_line(words) + std::string(m_list ? "" : kLineEnd));
    }

    void end_list() {
        if (m_list) write("");
        m_list = false;
    }

    void follow(const Command& command, std::string_view rest) {
        using Becomes = Command::Becomes;
        switch (command.becomes) {
        case Becomes::nothing: return;
        case Becomes::words:
            end_list();
            return write(readable_line(trimmed(rest)) + std::string(kLineEnd));
        case Becomes::label:
            end_list();
            return write(std::string(command.label) + readable_line(trimmed(rest)) + std::string(kLineEnd));
        case Becomes::item: return write_item(command, rest);
        case Becomes::code:
            end_list();
            write(kFence);
            m_example = true;
        }
    }

    // "@param[in] count how many", where Markdown may write "\[in]".
    void write_item(const Command& command, std::string_view rest) {
        if (rest.starts_with("[") || rest.starts_with("\\[")) rest.remove_prefix(std::min(rest.find(']') + 1, rest.size()));
        const std::string name = command.name == "li" ? std::string() : as_code(take_word(rest)) + " ";
        write("- " + name + readable_line(trimmed(rest)));
        m_list = true;
    }

    void read_example(std::string_view line, std::string_view words) {
        const std::string_view name = letters_at(words, command_sign(words, 0));
        if (name == "endcode" || name == "endverbatim") {
            m_example = false;
            return write(kFence);
        }
        while (!line.empty() && is_space(line.back())) line.remove_suffix(1);
        write(without_escapes(line));
    }

    std::string m_out;
    bool m_first = true;
    bool m_code = false;    // a block of code as the server wrote it
    bool m_example = false; // between "@code" and "@endcode"
    bool m_list = false;    // the last line became an item
    bool m_full = false;    // the last line had no room for more
};

bool has_commands(const syntax::Language& language) {
    static constexpr std::array<std::string_view, 6> kNames = {"c", "cpp", "objective-c", "objective-cpp", "cuda", "arduino"};
    return std::find(kNames.begin(), kNames.end(), language.id) != kNames.end();
}

} // namespace

std::string readable_comment(std::string markdown, const syntax::Language& language) {
    if (!has_commands(language)) return markdown;
    Rewriter rewriter;
    for (std::string_view left = markdown;;) {
        const std::size_t end = left.find('\n');
        rewriter.read(left.substr(0, end));
        if (end == std::string_view::npos) return rewriter.take();
        left.remove_prefix(end + 1);
    }
}

} // namespace guoi::lsp
