#include "support/bad_bytes.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <memory>

// Only there in the builds with a checker. It calls this when it ends the program.
extern "C" __attribute__((weak)) void __sanitizer_set_death_callback(void (*callback)());

namespace guoi::test {

namespace {

constexpr std::size_t kLongest = 50'000;
// Seconds of work for one text, on GitHub's slowest computer. The thread check
// looks at every step: a text that is read in 0.3 seconds took 5.4 there.
#if defined(__SANITIZE_THREAD__)
constexpr double kPatience = 30;
#else
constexpr double kPatience = 5;
#endif
constexpr std::string_view kDigits = "0123456789";

// Signs that often mean something, letters cut in two, bytes that are none, and
// signs nobody sees.
const std::vector<std::string> kSigns = {
    std::string(1, '\0'), "\n", "\r", "\r\n", "\t", " ", "\"", "'", "\\", "/", "//", "../", "*", "**", "?", "[", "]", "{", "}", "(", ")",
    ",", ":", ";", "#", "!", "-", "--", "=", "$", "%", "%00", "%2F", "&", "<", ">", "|", "~", "@", "^", "`", "```", "\x01", "\x1b", "\x7f",
    "\xC3\xA9", "\xE2\x82\xAC", "\xF0\x9F\x98\x80", "\xEF\xBB\xBF", "\xFF\xFE", "\xFE\xFF", "\xED\xA0\x80", "\xF4\x90\x80\x80", "\xC0\x80",
    "\xFF", "\x80", "\xC3", "\xE2\x82", "\xF0\x9F\x98", "\xE2\x80\xAE", "\xE2\x80\x8B", "\xE2\x80\x8D", "\xCC\x81", "\xEF\xB8\x8F"};
// The last ones that fit into a number, and the first that do not.
const std::vector<std::string> kNumbers = {"0", "-1", "1", "2", "2147483647", "2147483648", "4294967295", "9223372036854775807",
                                           "9223372036854775808", "-9223372036854775809", "1e400", "1e-400", "0.1"};

const std::string& one_of(const std::vector<std::string>& all, Chance& chance) { return all[chance() % all.size()]; }

std::size_t place_in(const std::string& text, Chance& chance) { return chance() % (text.size() + 1); }

std::string some_piece(const BadBytes& from, Chance& chance) {
    if (!from.pieces.empty() && chance() % 3 != 0) return one_of(from.pieces, chance);
    if (chance() % 4 == 0) return one_of(kNumbers, chance);
    if (chance() % 3 != 0) return one_of(kSigns, chance);
    const std::string& example = one_of(from.examples, chance);
    return example.substr(place_in(example, chance), 40);
}

// ── What can go wrong with a text ──────────────────────────────────────────

void leave_something_out(std::string& text, const BadBytes&, Chance& chance) {
    const std::size_t at = place_in(text, chance);
    text.erase(at, 1 + chance() % 12);
}

void lose_the_end(std::string& text, const BadBytes&, Chance& chance) { text.resize(place_in(text, chance)); }

void change_a_byte(std::string& text, const BadBytes&, Chance& chance) {
    const std::size_t at = place_in(text, chance);
    if (at < text.size()) text[at] = static_cast<char>(chance() % 256);
}

void change_a_number(std::string& text, const BadBytes&, Chance& chance) {
    const std::size_t from = text.find_first_of(kDigits, place_in(text, chance));
    if (from == std::string::npos) return;
    const std::size_t to = std::min(text.find_first_not_of(kDigits, from), text.size());
    text.replace(from, to - from, one_of(kNumbers, chance));
}

void put_something_in(std::string& text, const BadBytes& from, Chance& chance) {
    const std::string piece = some_piece(from, chance);
    text.insert(place_in(text, chance), piece);
}

// Something nested very deep, or very long.
void repeat_something(std::string& text, const BadBytes& from, Chance& chance) {
    const std::string piece = some_piece(from, chance);
    const std::size_t most = chance() % 6 == 0 ? 6000 : 30;
    std::string many;
    for (std::size_t times = 1 + chance() % most; times > 0 && many.size() < kLongest; --times) many += piece;
    text.insert(place_in(text, chance), many);
}

void put_an_example_in(std::string& text, const BadBytes& from, Chance& chance) {
    const std::size_t at = place_in(text, chance);
    text.insert(at, one_of(from.examples, chance));
}

constexpr std::array kSpoil = {leave_something_out, lose_the_end,     change_a_byte,    change_a_number,
                               put_something_in,    put_something_in, repeat_something, put_an_example_in};

// ── Which text it was ──────────────────────────────────────────────────────

std::string written_out(std::string_view bytes) {
    std::string out;
    for (const char c : bytes.substr(0, 3000)) {
        std::array<char, 5> code{};
        const bool letter = c >= ' ' && c <= '~' && c != '\\';
        if (!letter) std::snprintf(code.data(), code.size(), "\\x%02x", static_cast<unsigned char>(c));
        out += letter ? std::string(1, c) : std::string(code.data());
    }
    return out + (bytes.size() > 3000 ? "..." : "");
}

std::string_view g_reading;

void say_which() { std::fprintf(stderr, "It was reading these %zu bytes: %s\n", g_reading.size(), written_out(g_reading).c_str()); }

double seconds_worked() {
    std::timespec time{};
    ::clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &time);
    return static_cast<double>(time.tv_sec) + static_cast<double>(time.tv_nsec) * 1e-9;
}

} // namespace

void with_bad_bytes(const BadBytes& from, const std::function<void(std::string_view, Chance&)>& read) {
    if (__sanitizer_set_death_callback) __sanitizer_set_death_callback(say_which);
    const char* const more = std::getenv("GUOI_MORE_BAD_BYTES");
    const int rounds = from.rounds * std::max(1, more ? std::atoi(more) : 1);
    Chance chance(1);
    for (int round = 0; round < rounds; ++round) {
        std::string text = one_of(from.examples, chance);
        for (auto times = chance() % 6; times > 0; --times) kSpoil[chance() % kSpoil.size()](text, from, chance);
        text.resize(std::min(text.size(), kLongest));
        const std::unique_ptr<char[]> exact(new char[text.size()]);
        std::ranges::copy(text, exact.get());
        g_reading = {exact.get(), text.size()};
        INFO("round ", round, ", ", text.size(), " bytes: ", written_out(text));
        Chance own(static_cast<Chance::result_type>(round));
        const double before = seconds_worked();
        read(g_reading, own);
        CHECK(seconds_worked() - before < kPatience);
    }
    g_reading = {};
}

} // namespace guoi::test
