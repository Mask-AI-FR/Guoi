#include "complete/completer.hpp"
#include "complete/words.hpp"
#include "platform/tasks.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

using namespace guoi::complete;
using guoi::text::Text;

namespace {

std::vector<std::string> plain(std::vector<Word> words) {
    std::vector<std::string> out;
    for (Word& word : words) out.push_back(std::move(word.text));
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<std::string> found(std::string_view typed, const std::string& path = "/a.py") {
    std::vector<std::string> out;
    for (const FoundWord& word : find_words(typed, path, 50)) out.push_back(word.text);
    std::sort(out.begin(), out.end());
    return out;
}

double milliseconds(const std::function<void()>& work) {
    const auto start = std::chrono::steady_clock::now();
    work();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

} // namespace

TEST_CASE("words are names: no numbers, nothing very short or very long") {
    const Text text("price = 12px + 0xFFaa; no_1 caf\xC3\xA9 ab " + std::string(80, 'k') + " $scope price");
    CHECK(plain(words_of(text, "")) == std::vector<std::string>{"$scope", "caf\xC3\xA9", "no_1", "price"});
    CHECK(plain(words_of(Text(".btn { background-color: -moz-box }"), "-")) ==
          std::vector<std::string>{"background-color", "btn", "moz-box"});
}

TEST_CASE("a word that lies over two blocks of a big text stays whole") {
    std::string big;
    for (int i = 0; i < 20'000; ++i) big += "wordnumber_" + std::to_string(i % 500) + "\n";
    CHECK(words_of(Text(big), "").size() == 500);
}

TEST_CASE("the words of all open files are offered in each of them") {
    remember_words("/a.py", Text("customer = order_total"));
    remember_words("/b.py", Text("customer_name = 1"));
    guoi::platform::settle();
    CHECK(found("cust") == std::vector<std::string>{"customer", "customer_name"});
    CHECK(found("customer") == std::vector<std::string>{"customer_name"});
    CHECK(found("ot") == std::vector<std::string>{"order_total"});

    remember_words("/a.py", Text("client = 2"));
    guoi::platform::settle();
    CHECK(found("cust") == std::vector<std::string>{"customer_name"});
    forget_words("/b.py");
    CHECK(found("cust").empty());
    forget_words("/a.py");
}

TEST_CASE("nearby words know how far away they are, without the one being typed") {
    const Text text("price = 1\n\n\nname = price\n\nnam\nname\n");
    const Nearby near = words_near(text, {5, 3}, "");
    CHECK(near.at("name") == 1);
    CHECK(near.at("price") == 2);
    CHECK(near.count("nam") == 0);
}

TEST_CASE("where a name begins and ends") {
    const Text text("a.get_user(b); x-y");
    CHECK(name_start(text, {0, 7}, "").column == 2);
    CHECK(name_end(text, {0, 7}, "").column == 10);
    CHECK(name_start(text, {0, 2}, "").column == 2);
    CHECK(name_start(text, {0, 18}, "-").column == 15);
    CHECK(name_start(text, {7, 3}, "").column == 0);
}

TEST_CASE("ten megabytes do not hold up the window") {
    std::string big;
    while (big.size() < 10'000'000) big += "    value_" + std::to_string(big.size() % 90'001) + " = compute(first, second) + 12\n";
    const Text text(big);
    CHECK(milliseconds([&] { remember_words("/big.py", text); }) < 5);
    guoi::platform::settle();
    CHECK(milliseconds([&] { remember_words("/big.py", text); }) < 5);
    CHECK_FALSE(found("comp", "/big.py").empty());
    std::vector<double> times;
    for (int i = 0; i < 5; ++i) times.push_back(milliseconds([&] { (void)find_words("v1", "/big.py", 50); }));
    const double searching = *std::min_element(times.begin(), times.end());
    const double looking = milliseconds([&] { (void)words_near(text, {100'000, 4}, ""); });
    MESSAGE("searching the words of 10 MB: ", searching, " ms, words nearby: ", looking, " ms");
    CHECK(searching < 40);
    CHECK(looking < 40);
    guoi::platform::settle();
    forget_words("/big.py");
}
