#include "project/only_in.hpp"

#include "project/listing.hpp"

#include <algorithm>

namespace guoi::project {

namespace {

std::string_view trimmed(std::string_view text) {
    const std::size_t start = text.find_first_not_of(" \t");
    if (start == std::string_view::npos) return {};
    return text.substr(start, text.find_last_not_of(" \t") - start + 1);
}

std::string line_of(std::string pattern) {
    // These two mean something else at the start of a line.
    if (pattern.starts_with('#') || pattern.starts_with('!')) pattern.insert(0, "\\");
    return pattern + "\n";
}

std::string as_patterns(std::string_view typed) {
    std::string letters;
    for (const char c : typed) {
        if (c == '[') letters += '\\';
        letters += c;
    }
    if (typed.find_first_of("*?/") == std::string_view::npos) letters = "*" + letters + "*";
    // "*.[ch]" is a choice of letters, but "[id]" a folder of many web projects.
    const bool has_choice = typed.find('[') != std::string_view::npos;
    return line_of(letters) + (has_choice ? line_of(std::string(typed)) : std::string());
}

// A folder that fits takes everything inside it along.
bool fits(const Patterns& patterns, std::string_view path) {
    for (std::size_t slash = path.find('/'); slash != std::string_view::npos; slash = path.find('/', slash + 1)) {
        if (patterns.decide(path.substr(0, slash), true) == Patterns::Verdict::hide) return true;
    }
    return patterns.decide(path, false) == Patterns::Verdict::hide;
}

} // namespace

OnlyIn::OnlyIn(std::string_view typed, const std::string& root) {
    std::string wanted, unwanted;
    while (!typed.empty()) {
        const std::size_t comma = std::min(typed.find(','), typed.size());
        std::string_view one = trimmed(typed.substr(0, comma));
        typed.remove_prefix(std::min(comma + 1, typed.size()));
        const bool leave_out = one.starts_with('!');
        if (leave_out) one = trimmed(one.substr(1));
        const auto path = pasted_path(one, root);
        if (path ? path->empty() : one.empty()) continue; // everything, or nothing typed yet
        (leave_out ? unwanted : wanted) += as_patterns(path ? "/" + *path : std::string(one));
    }
    m_wanted = Patterns(wanted);
    m_unwanted = Patterns(unwanted);
}

bool OnlyIn::takes(std::string_view path) const {
    if (!m_wanted.empty() && !fits(m_wanted, path)) return false;
    return m_unwanted.empty() || !fits(m_unwanted, path);
}

} // namespace guoi::project
