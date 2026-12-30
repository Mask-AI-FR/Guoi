#include "text/matcher.hpp"

#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <utility>

namespace guoi::text {

namespace {

constexpr std::size_t kLongestPattern = 4000;       // bytes somebody can type
[[maybe_unused]] constexpr std::size_t kBiggestPattern = 2'000'000;  // "((a{1,999}){1,999}){1,999}" would need gigabytes
constexpr std::uint32_t kMostTries = 2'000'000;     // for one match; see too_hard
constexpr std::uint32_t kMostMemory = 64 * 1024;    // KB, when there is no just-in-time compiler
constexpr std::size_t kStackStart = 32 * 1024;
constexpr std::size_t kStackMost = 4 * 1024 * 1024; // only taken when a match needs it
constexpr auto kLongest = std::chrono::seconds(4);  // for one text: slow at each place is slow too
constexpr std::size_t kPlaces = 512;                // where a match may start, between two looks at the clock
constexpr std::size_t kMostRead = 1'000'000'000;    // bytes in one call of PCRE2: about a second

template <auto Free> struct With {
    template <class T> void operator()(T* thing) const { Free(thing); }
};
using Code = std::unique_ptr<pcre2_code, With<pcre2_code_free>>;
using Data = std::unique_ptr<pcre2_match_data, With<pcre2_match_data_free>>;
using Context = std::unique_ptr<pcre2_match_context, With<pcre2_match_context_free>>;
using CompileContext = std::unique_ptr<pcre2_compile_context, With<pcre2_compile_context_free>>;
using Stack = std::unique_ptr<pcre2_jit_stack, With<pcre2_jit_stack_free>>;

PCRE2_SPTR bytes_of(std::string_view text) { return reinterpret_cast<PCRE2_SPTR>(text.data()); }

bool is_ascii(std::string_view text) {
    return std::ranges::all_of(text, [](char c) { return static_cast<unsigned char>(c) < 0x80; });
}

// Every sign means itself.
std::string escaped(std::string_view words) {
    std::string out;
    for (const char c : words) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte < 0x80 && !std::isalnum(byte) && c != '_') out += '\\';
        out += c;
    }
    return out;
}

// Neither end may lie inside a word. "$price" ends and starts well in "a$price":
// only a letter next to a letter counts.
std::string as_whole_word(const std::string& pattern) {
    return R"((?:(?<!\w)|(?!\w))(?:)" + pattern + R"()(?:(?!\w)|(?<!\w)))";
}

// "(?s)" and "(?is:": a dot is a line break too then.
bool lets_dots_cross(std::string_view pattern, std::size_t at) {
    if (pattern.substr(at, 2) != "(?") return false;
    for (std::size_t i = at + 2; i < pattern.size() && std::isalpha(static_cast<unsigned char>(pattern[i])); ++i) {
        if (pattern[i] == 's') return true;
    }
    return false;
}

bool asks_for_line_breaks(std::string_view pattern) {
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] == '\n' || lets_dots_cross(pattern, i)) return true;
        if (pattern[i] != '\\' || ++i == pattern.size()) continue;
        if (pattern[i] == 'n' || pattern[i] == 'R') return true;
    }
    return false;
}

std::size_t next_character(std::string_view text, std::size_t at) {
    ++at;
    while (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80) ++at;
    return at;
}

// Nothing can end a call of PCRE2 from outside, and a pattern may read all the
// rest of a line of some megabytes again from every place in it, which takes
// hours. So one call looks at a few places only, fewer the more there is to read.
std::size_t places_in_one_call(std::size_t bytes) {
    return std::clamp<std::size_t>(kMostRead / std::max<std::size_t>(bytes, 1), 1, kPlaces);
}

// Ends the search in a text that takes too long, or that nobody wants any more.
class Watch {
public:
    explicit Watch(const std::atomic<bool>* stop) : m_stop(stop) {}
    // Done means: go on.
    [[nodiscard]] Matcher::End look() {
        m_passed = 0;
        if (m_stop && *m_stop) return Matcher::End::stopped;
        return std::chrono::steady_clock::now() > m_latest ? Matcher::End::too_hard : Matcher::End::done;
    }
    // The same, but only now and then: most places cost less than looking at the clock.
    [[nodiscard]] Matcher::End passed(std::size_t places) {
        m_passed += places;
        return m_passed < kPlaces ? Matcher::End::done : look();
    }

private:
    const std::atomic<bool>* m_stop;
    const std::chrono::steady_clock::time_point m_latest = std::chrono::steady_clock::now() + kLongest;
    std::size_t m_passed = 0;
};

} // namespace

struct Matcher::Tools {
    std::string trouble;
    bool by_line = false;
    bool in_steps = false; // plain words are quick everywhere
    Code code;
    Data data;
    Context context{pcre2_match_context_create(nullptr)};
    Stack stack{pcre2_jit_stack_create(kStackStart, kStackMost, nullptr)};
    Match match; // used again for each one, so that a million matches need no memory

    void make_ready(const SearchFor& wanted);
    [[nodiscard]] Code compile(const std::string& pattern, std::uint32_t options);
    [[nodiscard]] End in_piece(std::string_view piece, std::size_t from, const std::function<bool(const Match&)>& found, Watch& watch);
    void take_match(std::string_view piece, std::size_t from, int count);
};

Code Matcher::Tools::compile(const std::string& pattern, std::uint32_t options) {
    const CompileContext limits(pcre2_compile_context_create(nullptr));
    pcre2_set_max_pattern_length(limits.get(), kLongestPattern);
#if PCRE2_MAJOR > 10 || PCRE2_MINOR >= 44
    pcre2_set_max_pattern_compiled_length(limits.get(), kBiggestPattern);
#endif // an older one, such as that of Ubuntu 24.04, stops by itself at 64 KB
    // A file with both kinds of line ends keeps its '\r' in the text.
    pcre2_set_newline(limits.get(), PCRE2_NEWLINE_ANYCRLF);
    int error = 0;
    std::size_t place = 0;
    Code made(pcre2_compile(bytes_of(pattern), pattern.size(), options, &error, &place, limits.get()));
    if (made) return made;
    if (error == PCRE2_ERROR_PATTERN_STRING_TOO_LONG) {
        trouble = "This is too long to search for"; // also when it is no pattern
        return nullptr;
    }
    std::array<PCRE2_UCHAR, 256> words{};
    pcre2_get_error_message(error, words.data(), words.size());
    trouble = std::string("This pattern does not work: ") + reinterpret_cast<const char*>(words.data());
    return nullptr;
}

void Matcher::Tools::make_ready(const SearchFor& wanted) {
    const std::uint32_t any_case = wanted.match_case ? 0 : PCRE2_CASELESS;
    // "\C" would cut a character in two.
    const std::uint32_t every_language = PCRE2_UTF | PCRE2_UCP | PCRE2_MULTILINE | PCRE2_NEVER_BACKSLASH_C;
    if (wanted.pattern) {
        by_line = !asks_for_line_breaks(wanted.words);
        // "\G" means the place where a call starts, so there has to be only one.
        in_steps = wanted.words.find("\\G") == std::string::npos;
        const std::uint32_t options = every_language | any_case | (in_steps ? PCRE2_USE_OFFSET_LIMIT : 0);
        // On its own first: "a)(b" is a mistake, but would work inside other brackets.
        code = compile(wanted.words, options);
        if (code && wanted.whole_word) code = compile(as_whole_word(wanted.words), options);
    } else if (wanted.whole_word) {
        code = compile(as_whole_word(escaped(wanted.words)), every_language | any_case);
    } else {
        // Byte by byte is faster, and right for letters without accents.
        const std::uint32_t letters = is_ascii(wanted.words) ? 0 : PCRE2_UTF;
        code = compile(wanted.words, letters | any_case | PCRE2_LITERAL);
    }
    if (!code) return;
    // Without it (a system that forbids new machine code) the slower way
    // inside pcre2_match() finds the same.
    static_cast<void>(pcre2_jit_compile(code.get(), PCRE2_JIT_COMPLETE));
    data.reset(pcre2_match_data_create_from_pattern(code.get(), nullptr));
    pcre2_set_match_limit(context.get(), kMostTries);
    pcre2_set_heap_limit(context.get(), kMostMemory);
    pcre2_jit_stack_assign(context.get(), nullptr, stack.get());
}

void Matcher::Tools::take_match(std::string_view piece, std::size_t from, int count) {
    const std::size_t* const places = pcre2_get_ovector_pointer(data.get());
    const std::size_t end = places[1];
    const std::size_t start = std::min(places[0], end); // "\K" can put it behind the end
    match.start = from + start;
    match.end = from + end;
    match.groups.clear();
    match.groups.push_back(piece.substr(start, end - start));
    // The last groups are missing in `count` when they caught nothing.
    const auto all = static_cast<int>(pcre2_get_ovector_count(data.get()));
    for (int i = 1; i < all; ++i) {
        const std::size_t at = places[2 * i];
        const bool caught = i < count && at != PCRE2_UNSET && places[2 * i + 1] >= at;
        match.groups.push_back(caught ? piece.substr(at, places[2 * i + 1] - at) : std::string_view());
    }
}

Matcher::End Matcher::Tools::in_piece(std::string_view piece, std::size_t from, const std::function<bool(const Match&)>& found, Watch& watch) {
    const std::size_t places = in_steps ? places_in_one_call(piece.size()) : piece.size() + 1;
    for (std::size_t at = 0; at <= piece.size();) {
        const std::size_t last = at + places - 1;
        const bool to_the_end = last >= piece.size();
        pcre2_set_offset_limit(context.get(), to_the_end ? PCRE2_UNSET : last); // behind the end it is a mistake
        const int count = pcre2_match(code.get(), bytes_of(piece), piece.size(), at, PCRE2_NO_UTF_CHECK, data.get(), context.get());
        if (count == PCRE2_ERROR_NOMATCH) {
            if (to_the_end) return End::done;
            if (const End end = watch.look(); end != End::done) return end;
            at = next_character(piece, last);
            continue;
        }
        // The limits are reached, or there is no memory left. Going on with the
        // next place would show half of the matches as if they were all.
        if (count < 0) return End::too_hard;
        take_match(piece, from, count);
        if (!found(match)) return End::stopped;
        const std::size_t end = match.end - from;
        if (const End how = watch.passed(end - std::min(at, end)); how != End::done) return how;
        // A match without any text would be found at the same place for ever.
        at = std::max(match.start == match.end ? next_character(piece, end) : end, at + (end <= at ? 1 : 0));
    }
    return End::done;
}

Matcher::Matcher(const SearchFor& wanted) : m_tools(std::make_unique<Tools>()) { m_tools->make_ready(wanted); }
Matcher::~Matcher() = default;
Matcher::Matcher(Matcher&&) noexcept = default;
Matcher& Matcher::operator=(Matcher&&) noexcept = default;

const std::string& Matcher::trouble() const { return m_tools->trouble; }

Matcher::End Matcher::each(std::string_view text, const std::function<bool(const Match&)>& found, const std::atomic<bool>* stop) {
    if (!m_tools->code) return End::done;
    Watch watch(stop);
    if (!m_tools->by_line) return m_tools->in_piece(text, 0, found, watch);
    for (std::size_t start = 0; start <= text.size();) {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        if (const End how = m_tools->in_piece(text.substr(start, end - start), start, found, watch); how != End::done) return how;
        if (const End how = watch.passed(end + 1 - start); how != End::done) return how;
        start = end + 1;
    }
    return End::done;
}

namespace {

// Reads "12" of "$12": two digits when there are so many brackets, else one.
// Returns how many bytes it took, 0 when there is no such group.
std::size_t group_number(std::string_view digits, std::size_t groups, std::size_t& number) {
    std::size_t taken = 0;
    std::size_t read = 0;
    for (std::size_t i = 0; i < 2 && i < digits.size() && std::isdigit(static_cast<unsigned char>(digits[i])); ++i) {
        read = read * 10 + static_cast<std::size_t>(digits[i] - '0');
        if (read >= groups) break;
        taken = i + 1;
        number = read;
    }
    return taken;
}

// What the sign behind a backslash stands for, 0 when it stands for nothing.
char meaning_of(char sign) {
    if (sign == 'n') return '\n';
    if (sign == 't') return '\t';
    return sign == '\\' ? '\\' : '\0';
}

} // namespace

std::string fill_in(std::string_view replacement, const std::vector<std::string_view>& groups) {
    std::string out;
    for (std::size_t i = 0; i < replacement.size(); ++i) {
        const char sign = replacement[i];
        const char next = i + 1 < replacement.size() ? replacement[i + 1] : '\0';
        std::size_t number = 0;
        if (const char meant = sign == '\\' ? meaning_of(next) : '\0'; meant != '\0') {
            out += meant;
            ++i;
        } else if (sign == '$' && next == '$') {
            out += '$';
            ++i;
        } else if (sign == '$' && next == '&' && !groups.empty()) {
            out += groups[0];
            ++i;
        } else if (const std::size_t digits = sign == '$' ? group_number(replacement.substr(i + 1), groups.size(), number) : 0; digits > 0) {
            out += groups[number];
            i += digits;
        } else {
            out += sign;
        }
    }
    return out;
}

} // namespace guoi::text
