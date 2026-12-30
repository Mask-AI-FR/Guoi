#include "terminal/links.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace guoi::terminal {

namespace {

constexpr int kRowsAround = 12; // a longer line is data and not a message
constexpr std::size_t npos = std::string_view::npos;

bool is_digit(char byte) { return byte >= '0' && byte <= '9'; }

// Reads a number at `at` and moves behind it. 0 when there is none.
int read_number(std::string_view text, std::size_t& at) {
    int out = 0;
    const auto [end, error] = std::from_chars(text.data() + at, text.data() + text.size(), out);
    if (error != std::errc{} || out < 0) return 0;
    at = static_cast<std::size_t>(end - text.data());
    return out;
}

bool skip(std::string_view text, std::size_t& at, std::string_view wanted) {
    if (!text.substr(std::min(at, text.size())).starts_with(wanted)) return false;
    at += wanted.size();
    return true;
}

// Behind the last byte that belongs to an address that begins at `from`.
std::size_t address_end(std::string_view text, std::size_t from) {
    std::size_t end = std::min(text.find_first_of(" \t\"'<>`{}|\\^", from), text.size());
    while (end > from) {
        const char last = text[end - 1];
        const std::string_view all = text.substr(from, end - from);
        // "(see https://example.org/a_(b))": only the bracket that was opened belongs.
        const bool lonely = (last == ')' && std::ranges::count(all, ')') > std::ranges::count(all, '(')) ||
                            (last == ']' && std::ranges::count(all, ']') > std::ranges::count(all, '['));
        if (!lonely && std::string_view(".,:;!?").find(last) == npos) break;
        --end;
    }
    return end;
}

std::optional<FoundLink> address_in(std::string_view text, std::size_t at) {
    for (std::size_t from = text.find("http"); from != npos && from <= at; from = text.find("http", from + 4)) {
        std::size_t rest = from + 4;
        (void)skip(text, rest, "s");
        if (!skip(text, rest, "://")) continue;
        const std::size_t end = address_end(text, from);
        if (end > rest && at < end) return FoundLink{{std::string(text.substr(from, end - from)), {}, 0, 0}, from, end};
    }
    return std::nullopt;
}

// Python: File "shop/prices.py", line 12
std::optional<FoundLink> quoted_file_in(std::string_view text, std::size_t at) {
    constexpr std::string_view kBegin = "File \"";
    const std::size_t from = text.substr(0, std::min(at + kBegin.size(), text.size())).rfind(kBegin);
    if (from == npos) return std::nullopt;
    const std::size_t name = from + kBegin.size();
    std::size_t end = text.find('"', name);
    if (end == npos || end == name) return std::nullopt;
    FoundLink out{{{}, std::string(text.substr(name, end - name)), 0, 0}, name, end};
    ++end;
    if (skip(text, end, ", line ")) out.link.line = read_number(text, end);
    if (out.link.line > 0) out.to = end;
    if (at < from || at >= std::max(out.to, end)) return std::nullopt;
    return out;
}

// What follows the name: ":12", ":12:5", "(12,5)", "(12)".
void read_numbers(std::string_view text, FoundLink& out) {
    std::size_t at = out.to;
    const bool brackets = skip(text, at, "(");
    if (!brackets && !skip(text, at, ":")) return;
    const int line = read_number(text, at);
    if (line == 0) return;
    std::size_t behind = at;
    int column = 0;
    if (skip(text, behind, brackets ? "," : ":")) column = read_number(text, behind);
    if (column > 0) at = behind;
    if (brackets && !skip(text, at, ")")) return;
    out.link.line = line;
    out.link.column = column;
    out.to = at;
}

bool belongs_to_name(char byte) {
    const auto value = static_cast<unsigned char>(byte);
    return value > ' ' && value != 0x7F && std::string_view("\"'`<>|*?[]{}(),;=:$&").find(byte) == npos;
}

struct Part {
    std::size_t from = 0;
    std::size_t to = 0;
};

// The name at `at`. On one of the numbers behind a name: the one before them.
std::optional<Part> name_at(std::string_view text, std::size_t at) {
    std::size_t inside = at;
    while (inside > 0 && (is_digit(text[inside]) || std::string_view(":,()").find(text[inside]) != npos)) --inside;
    if (!belongs_to_name(text[inside])) inside = at;
    if (!belongs_to_name(text[inside])) return std::nullopt;
    Part out{inside, inside + 1};
    while (out.from > 0 && belongs_to_name(text[out.from - 1])) --out.from;
    while (out.to < text.size() && belongs_to_name(text[out.to])) ++out.to;
    return out;
}

// Without what only stands around it: "file://", and the end of a sentence.
Part bare(std::string_view text, Part name) {
    if (name.from >= 5 && text.substr(name.from - 5, 5) == "file:" && text.substr(name.from).starts_with("//")) name.from += 2;
    if (text[name.to - 1] == '.' && name.to > name.from + 1) --name.to;
    return name;
}

std::optional<FoundLink> file_in(std::string_view text, std::size_t at) {
    const std::optional<Part> around = name_at(text, at);
    if (!around) return std::nullopt;
    const auto [from, end] = bare(text, *around);
    if (from >= end) return std::nullopt;
    FoundLink out{{{}, std::string(text.substr(from, end - from)), 0, 0}, from, end};
    read_numbers(text, out);
    if (at < out.from || at >= out.to) return std::nullopt;
    return out;
}

// The words of a whole line, and which cell each byte comes from.
struct LineWords {
    std::string text;
    std::vector<Place> places;
    std::size_t at = npos; // the byte of the cell that was asked for
};

void add_row(LineWords& to, std::int64_t number, const Line& row, Place wanted) {
    for (int cell = 0; cell < static_cast<int>(row.cells.size()); ++cell) {
        if (Place{number, cell} == wanted) {
            const bool behind_a_wide_one = row.cells[static_cast<std::size_t>(cell)] == kSecondHalf && !to.text.empty();
            to.at = to.text.size() - (behind_a_wide_one ? 1 : 0);
        }
        to.text += whole_text_of(row, cell, cell + 1);
        to.places.resize(to.text.size(), {number, cell});
    }
}

LineWords line_around(const Screen& screen, Place place) {
    std::int64_t first = place.row;
    while (first > screen.first_row() && first > place.row - kRowsAround && screen.row(first).continues) --first;
    LineWords out;
    for (std::int64_t number = first; number < std::min(screen.end_row(), place.row + kRowsAround); ++number) {
        const Line row = screen.row(number);
        if (number > first && !row.continues) break;
        add_row(out, number, row, place);
    }
    return out;
}

} // namespace

std::optional<FoundLink> link_in(std::string_view text, std::size_t at) {
    if (at >= text.size()) return std::nullopt;
    if (auto found = address_in(text, at)) return found;
    if (auto found = quoted_file_in(text, at)) return found;
    return file_in(text, at);
}

std::optional<PlacedLink> link_at(const Screen& screen, Place place) {
    const LineWords line = line_around(screen, place);
    if (line.at == npos) return std::nullopt;
    const auto found = link_in(line.text, line.at);
    if (!found) return std::nullopt;
    Place last = line.places[found->to - 1];
    const Line row = screen.row(last.row);
    const auto next = static_cast<std::size_t>(last.cell) + 1;
    last.cell += next < row.cells.size() && row.cells[next] == kSecondHalf ? 2 : 1;
    return PlacedLink{found->link, {line.places[found->from], last}};
}

std::string find_file(std::string_view written, const std::vector<std::string>& folders) {
    const auto there = [](const std::filesystem::path& path) {
        std::error_code failed; // a file nobody may look at is one we do not open
        return std::filesystem::is_regular_file(path, failed);
    };
    std::filesystem::path path(written);
    if (written.starts_with("~/")) {
        const char* home = std::getenv("HOME");
        path = std::filesystem::path(home ? home : "/") / written.substr(2);
    }
    if (path.is_absolute()) return there(path) ? path.lexically_normal().string() : std::string();
    for (const std::string& folder : folders) {
        if (!folder.empty() && there(folder / path)) return (folder / path).lexically_normal().string();
    }
    // Git calls the two sides of a difference a/shop/prices.py and b/shop/prices.py.
    if (!written.starts_with("a/") && !written.starts_with("b/")) return {};
    return written.size() > 2 && written[2] != '/' ? find_file(written.substr(2), folders) : std::string();
}

} // namespace guoi::terminal
