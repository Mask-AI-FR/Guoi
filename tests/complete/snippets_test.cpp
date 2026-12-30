#include "complete/snippet_text.hpp"
#include "complete/snippets.hpp"
#include "platform/files.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>

using namespace guoi::complete;

namespace {

std::filesystem::path our_file() { return guoi::platform::resource_folder() / "languages" / "snippets.json"; }

} // namespace

TEST_CASE("every language has useful snippets that are well formed" * doctest::skip(!std::filesystem::exists(our_file()))) {
    const auto all = read_snippets(our_file());
    for (const char* language : {"python", "javascript", "typescript", "javascriptreact", "typescriptreact", "go", "rust", "c", "cpp", "java",
                                 "kotlin", "swift", "csharp", "php", "ruby", "html", "css", "shellscript", "sql", "dockerfile", "markdown"}) {
        CAPTURE(language);
        REQUIRE(all.count(language) == 1);
        CHECK(all.at(language).size() >= 6);
        for (const Snippet& snippet : all.at(language)) {
            CAPTURE(snippet.word);
            CHECK_FALSE(snippet.title.empty());
            const std::string simple = simple_snippet(snippet.body, {"Order.java", ""});
            CHECK(simple.find("$0") != std::string::npos);
            CHECK(without_places(simple).find("${") == (snippet.word == "fetch" ? without_places(simple).find("${response") : std::string::npos));
            CHECK(simple == simple_snippet(simple));
        }
    }
}

TEST_CASE("a word stands for one snippet in a language") {
    for (const auto& [language, snippets] : read_snippets(our_file())) {
        CAPTURE(language);
        std::vector<std::string> words;
        for (const Snippet& snippet : snippets) words.push_back(snippet.word);
        std::sort(words.begin(), words.end());
        CHECK(std::adjacent_find(words.begin(), words.end()) == words.end());
    }
}

TEST_CASE("a missing or broken file gives no snippets") {
    CHECK(read_snippets("/no/such/file.json").empty());
    const auto folder = std::filesystem::temp_directory_path() / "guoi-snippets-test";
    std::filesystem::create_directories(folder);
    std::ofstream(folder / "bad.json") << R"([{"languages": ["a", 3], "snippets": [{"word": 5}, {"word": "x"}, {"word": "y", "body": ["1", "2"]}]}, 7])";
    const auto all = read_snippets(folder / "bad.json");
    REQUIRE(all.count("a") == 1);
    REQUIRE(all.at("a").size() == 1);
    CHECK(all.at("a").front().body == "1\n2");
    std::filesystem::remove_all(folder);
}
