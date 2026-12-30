#include "git/comparison.hpp"
#include "git/diff_rows.hpp"
#include "git/git_command.hpp"
#include "git/plain_words.hpp"
#include "git/read_status.hpp"
#include "support/bad_bytes.hpp"
#include "text/encoding.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>

using namespace guoi;
using namespace std::string_literals;

namespace {

// What lies between two blocks is the same in both texts, and nothing is left over.
void check_blocks(const git::Comparison& comparison) {
    int before = 0, now = 0;
    for (const git::Block& block : comparison.blocks) {
        REQUIRE(block.before >= before);
        REQUIRE(block.before - before == block.now - now);
        for (; before < block.before; ++before, ++now) CHECK(comparison.before.at(static_cast<std::size_t>(before)) == comparison.now.at(static_cast<std::size_t>(now)));
        before += block.removed;
        now += block.added;
    }
    CHECK(static_cast<int>(comparison.before.size()) - before == static_cast<int>(comparison.now.size()) - now);
}

void check_marks(const std::unordered_map<int, std::vector<git::Piece>>& marks, const std::vector<std::string_view>& lines) {
    for (const auto& [number, pieces] : marks) {
        const int size = static_cast<int>(lines.at(static_cast<std::size_t>(number)).size());
        for (const git::Piece& piece : pieces) CHECK((piece.from >= 0 && piece.from <= piece.to && piece.to <= size));
    }
}

void check_rows(const std::vector<git::Row>& rows, const git::Comparison& comparison, test::Chance& chance) {
    for (const git::Row& row : rows) {
        CHECK(row.before < static_cast<int>(comparison.before.size()) + 1);
        CHECK(row.now < static_cast<int>(comparison.now.size()) + 1);
    }
    const int row = static_cast<int>(chance() % (rows.size() + 1));
    CHECK(git::next_change(rows, row) < static_cast<int>(rows.size()));
    CHECK(git::previous_change(rows, row) < static_cast<int>(rows.size()));
}

} // namespace

TEST_CASE("whatever Git writes about files and settings can be read") {
    const std::string number(40, '1');
    const std::string rights = " N... 100644 100644 100644 ";
    const test::BadBytes from{
        .examples = {"# branch.oid " + number + "\0# branch.head main\0# branch.upstream origin/main\0# branch.ab +1 -2\0"s + "1 .M" + rights + number + " " + number + " a b.txt\0"s +
                         "2 R." + rights + number + " " + number + " R100 new\0old\0"s + "u UU N... 100644 100644 100644 100644 " + number + " " + number + " " + number + " both\0? new.txt\0! x\0"s,
                     "1\t2\ta.txt\0-\t-\tpicture.png\0003\t4\t\0old\0new\0"s,
                     "global\0user.name\nA\0local\0remote.origin.url\nhttps://a.example/b.git\0local\0branch.main.remote\norigin\0local\0branch.main.merge\nrefs/heads/main\0"
                     "local\0filter.x.clean\ncat\0"s},
        .pieces = {"\0"s, "# branch.ab ", "+", "-", "1 ", "2 ", "u ", "? ", "R100 ", "\t", "S.M.", "local\0"s, "global\0"s, "remote.", ".url\n", "branch.", "filter.",
                   ".clean\n", "refs/heads/"},
        .rounds = 3000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance&) {
        for (const git::Entry& entry : git::parse_listing(bytes).entries) (void)git::what_happened(entry);
        (void)git::parse_numbers(bytes);
        const git::Settings settings = git::Settings::parse(bytes);
        for (const std::string& remote : settings.remotes()) (void)settings.place_of(remote);
        (void)settings.source_for("main");
        (void)settings.without_own_filters();
        (void)git::branch_of(bytes);
    });
}

TEST_CASE("what Git says becomes words that can be drawn, whatever is in it") {
    const std::string person = "name:word@"; // in two parts: the check for private words reads this file too
    const test::BadBytes from{.examples = {"fatal: unable to access 'https://" + person + "a.example/b.git/': Could not resolve host: a.example\nhint: x\n",
                                           "remote: error: x\nTo https://" + person + "c@d.example/x\n ! [rejected] main -> main (fetch first)\n", "ssh://git@a.example:22/x/y.git",
                                           "git@a.example:x/y.git", "C:\\x\\y"},
                              .pieces = {"https://", person, "@", "://", "ssh://", "fatal: ", "error: ", "hint: ", "remote: ", "\n", ".git", "/"},
                              .rounds = 3000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance&) {
        (void)git::said(bytes);
        (void)git::name_of_place(bytes);
        (void)git::file_name(bytes);
        CHECK(git::without_passwords(git::without_passwords(bytes)) == git::without_passwords(bytes));
        CHECK(text::valid_utf8(git::printable(bytes)));
    });
}

TEST_CASE("two texts that have nothing to do with each other can be compared") {
    const std::string between = "\n====\n";
    const test::BadBytes from{.examples = {"a\nb\nc\nd\n" + between + "a\nx\nc\nd\ne\n", "int main() { return 0; }\n}\n" + between + "int main(int n) { return n; }\n}\n", "a\n" + between,
                                           between + "\n\n\n"},
                              .pieces = {"\n", between, "}\n", "a\n", "  ", "return "},
                              .rounds = 400};
    test::with_bad_bytes(from, [&between](std::string_view bytes, test::Chance& chance) {
        const std::size_t cut = std::min(bytes.find(between), bytes.size());
        git::Versions versions;
        versions.before = text::from_bytes(bytes.substr(0, cut)).text;
        versions.now = text::from_bytes(bytes.substr(std::min(cut + between.size(), bytes.size()))).text;
        const auto comparison = git::compare(std::move(versions));
        check_blocks(*comparison);
        check_marks(comparison->marks.before, comparison->before);
        check_marks(comparison->marks.now, comparison->now);
        check_rows(git::rows_of(*comparison, {}), *comparison, chance);
        check_rows(git::rows_side_by_side(*comparison, {static_cast<int>(chance() % 5)}), *comparison, chance);
    });
}
