// Good examples, spoiled at random: for everything that reads what others wrote,
// such as a project, a server or a program. Whatever comes, a reader never
// crashes, never takes for ever and never points outside its text.
//
// Every run spoils them the same way: what failed once fails again. For more of
// it by hand, GUOI_MORE_BAD_BYTES=50 before a test program does fifty times as much.
#pragma once

#include <functional>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::test {

using Chance = std::mt19937_64;

struct BadBytes {
    std::vector<std::string> examples;
    std::vector<std::string> pieces; // words that mean something to this reader
    int rounds = 1000;
};

// `read` gets one text after the other, and chance for whatever else it decides.
// A text ends exactly where its memory ends, so the memory check on GitHub sees it
// when somebody reads on.
void with_bad_bytes(const BadBytes& from, const std::function<void(std::string_view bytes, Chance& chance)>& read);

} // namespace guoi::test
