// How names are compared by people: without looking at big letters and accents,
// and with numbers as numbers.
#pragma once

#include <string_view>

namespace guoi::project {

// The plain small letter of a letter: 'e' for 'É'. 0 for a loose accent, which
// some systems write after its letter.
[[nodiscard]] char32_t fold(char32_t codepoint);

// "file2" before "file10", "Dockerfile" next to "deploy.sh".
[[nodiscard]] bool comes_before(std::string_view a, std::string_view b);

} // namespace guoi::project
