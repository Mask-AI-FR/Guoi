#include "complete/completer.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using guoi::complete::fit;

namespace {

// The candidates that fit, best first.
std::vector<std::string> ordered(std::string_view typed, std::vector<std::string> candidates) {
    std::erase_if(candidates, [typed](const std::string& word) { return fit(typed, word) == 0; });
    std::stable_sort(candidates.begin(), candidates.end(),
                     [typed](const auto& a, const auto& b) { return fit(typed, a) > fit(typed, b); });
    return candidates;
}

std::vector<int> places(std::string_view typed, std::string_view word) {
    std::vector<int> out;
    CHECK(fit(typed, word, &out) > 0);
    return out;
}

} // namespace

TEST_CASE("the start of a word is the best fit, then the starts of its parts, then loose letters") {
    CHECK(ordered("get", {"budget", "gaebt", "grid_edge_top", "user_get", "GetUser", "getUser", "get", "set"}) ==
          std::vector<std::string>{"get", "getUser", "GetUser", "user_get", "grid_edge_top", "gaebt", "budget"});
}

TEST_CASE("a capital letter means the start of a part") {
    CHECK(fit("gU", "getUser") > fit("gU", "guess"));
    CHECK(fit("gu", "guess") > fit("gu", "getUser"));
    CHECK(places("gU", "getUser") == std::vector<int>{0, 3});
    CHECK(places("hs", "HTTPServer") == std::vector<int>{0, 4});
}

TEST_CASE("right case counts") {
    CHECK(fit("Pri", "Price") > fit("Pri", "price"));
    CHECK(fit("pri", "price") > fit("pri", "Price"));
    CHECK(fit("pri", "Price") > 0);
}

TEST_CASE("words that fit equally well get the same number") {
    CHECK(fit("pri", "price") == fit("pri", "private_and_long"));
    CHECK(fit("name", "user_name") == fit("name", "customer_name_of_order"));
}

TEST_CASE("letters by chance in the middle of a word do not fit") {
    CHECK(fit("he", "SchemaElement") == 0);
    CHECK(fit("me", "name") == 0);
    CHECK(fit("ame", "name") > 0);
    CHECK(fit("abc", "ab") == 0);
    CHECK(fit("xyz", "getUser") == 0);
    CHECK(fit("ug", "getUser") == 0);
}

TEST_CASE("letters spread over a long name do not fit, a shortened word does") {
    for (const char* word : {"SpeechRecognitionAlternative", "SVGAnimatedPreserveAspectRatio", "StorageEvent", "PageSwapEvent", "SecurityPolicyViolationEvent"}) {
        INFO(word);
        CHECK(fit("sav", word) == 0);
    }
    CHECK(fit("sav", "handleSave") > 0);
    for (const auto& [typed, word] : std::vector<std::pair<const char*, const char*>>{
             {"btn", "submitButton"}, {"cnt", "count"}, {"mgr", "OrderManager"}, {"qty", "quantity"}, {"db", "database"}, {"kbd", "keyboard"},
             {"pwd", "password"}, {"cfg", "configuration"}, {"dst", "destination"}, {"gtusr", "getUser"}, {"c_n", "customer_name"}, {"sav al", "Save all"}}) {
        INFO(typed);
        CHECK(fit(typed, word) > 0);
    }
}

TEST_CASE("the matching letters are those the eye expects") {
    CHECK(places("user", "getUser") == std::vector<int>{3, 4, 5, 6});
    CHECK(places("tun", "to_update_name") == std::vector<int>{0, 3, 10});
    CHECK(places("ord", "customer_order") == std::vector<int>{9, 10, 11});
    CHECK(places("", "anything").empty());
}

TEST_CASE("nothing typed fits everything, long and odd texts do no harm") {
    CHECK(fit("", "x") == 1);
    CHECK(fit("", "") == 1);
    const std::string long_word(5000, 'a');
    CHECK(fit("aaa", long_word) > 0);
    CHECK(fit(long_word, long_word) == 0);
    CHECK(fit("b", long_word) == 0);
    CHECK(fit("\xC3\xA9t", "\xC3\xA9t\xC3\xA9") > 0);
}
