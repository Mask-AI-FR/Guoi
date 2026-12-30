#include "platform/process.hpp"
#include "project/listing.hpp"
#include "project/rules.hpp"
#include "support.hpp"

#include <algorithm>
#include <random>
#include <set>
#include <sstream>

using namespace guoi;
using namespace guoi::project;
using guoi::test::Project;
namespace fs = std::filesystem;

namespace {

platform::Finished git(const fs::path& folder, std::vector<std::string> words, std::string input = {}) {
    words.insert(words.begin(), "git");
    return platform::run({std::move(words), folder.string(), {}, std::move(input)}, 20);
}

// Every file and folder below `folder`, from there. Never ".git".
void collect(const fs::path& folder, const fs::path& top, std::vector<std::string>& out) {
    for (const auto& one : fs::directory_iterator(folder)) {
        if (one.path().filename() == ".git") continue;
        out.push_back(one.path().lexically_relative(top).string());
        if (one.is_directory() && !one.is_symlink()) collect(one.path(), top, out);
    }
}

std::set<std::string> hidden_for_git(const Project& project) {
    std::vector<std::string> all;
    collect(project.path, project.path, all);
    std::string input;
    for (const std::string& one : all) input += one + '\0';
    const auto answer = git(project.path, {"check-ignore", "--no-index", "-z", "--stdin"}, input);
    REQUIRE(answer.code == 0);
    std::set<std::string> out;
    std::istringstream lines(answer.output);
    for (std::string line; std::getline(lines, line, '\0');) out.insert(line);
    return out;
}

void collect_hidden(const std::string& folder, const RulesPtr& above, const fs::path& top, std::set<std::string>& out) {
    const Listing listing = read_folder(folder, above);
    CHECK(listing.trouble.empty());
    for (const Entry& entry : listing.entries) {
        if (entry.ignored) out.insert(fs::path(entry.path).lexically_relative(top).string());
        if (entry.folder && !entry.link) collect_hidden(entry.path, entry.ignored ? listing.rules->hidden() : listing.rules, top, out);
    }
}

std::set<std::string> hidden_for_us(const Project& project) {
    std::set<std::string> out;
    collect_hidden(project.path.string(), Rules::above(project.path.string(), patterns_everywhere()), project.path, out);
    return out;
}

std::string only_in(const std::set<std::string>& a, const std::set<std::string>& b) {
    std::string out;
    for (const std::string& one : a) {
        if (!b.contains(one)) out += one + "\n";
    }
    return out;
}

void check_like_git(const Project& project, std::size_t at_least = 1) {
    const auto git_says = hidden_for_git(project);
    CHECK(git_says.size() >= at_least);
    const auto we_say = hidden_for_us(project);
    CHECK_MESSAGE(only_in(git_says, we_say) == "", "Git hides these, Guoi does not");
    CHECK_MESSAGE(only_in(we_say, git_says) == "", "Guoi hides these, Git does not");
}

} // namespace

TEST_CASE("a file is hidden exactly when Git ignores it") {
    const Project project;
    REQUIRE(git(project.path, {"init", "-q"}).code == 0);
    // Each line below is a pattern that is easy to get wrong.
    project.write(".gitignore",
                  "# a comment\n"
                  "\n"
                  "*.log\n"
                  "!keep.log\n"
                  "/top.txt\n"
                  "build/\n"
                  "docs/*.pdf\n"
                  "docs/**/*.tmp\n"
                  "**/cache\n"
                  "a/**/z\n"
                  "logs/**\n"
                  "\\#sharp\n"
                  "\\!bang\n"
                  "space \n"
                  "kept\\ \n"
                  "tab\t\n"
                  "[Bb]in\n"
                  "x[!0-9].dat\n"
                  "q?.dat\n"
                  "*.py[co]\n"
                  "[[:digit:]]x\n"
                  "[]-]odd\n"
                  "[a-\n"
                  "back\\\\slash\n"
                  "sub/\n"
                  "!sub/\n"
                  "deep/er/\n"
                  "foo*bar*baz\n"
                  "**foo\n"
                  "mid**dle\n"
                  "/anchored/**\n"
                  "!/anchored/keep\n"
                  "crlf.txt\r\n"
                  "é*.txt\n"
                  "/only/\n"
                  "nothing/**/\n"
                  "/\n"
                  "!\n"
                  "a/b/c/../d\n"
                  "trail/**/\n");
    project.write("docs/.gitignore", "*\n!*.md\n!.gitignore\n!deeper/\n");
    project.write("web/.gitignore", "/dist\nnode_modules\n!important.log\n*.map\n!/keep.map\n");
    project.write("web/src/.gitignore", "!*.map\n/x/y\n");
    project.write(".git/info/exclude", "secret*\n!secret.pub\n*.pub\n");
    for (const char* name :
         {"one.log", "keep.log", "deep/keep.log", "deep/two.log", "top.txt", "deep/top.txt", "build/out.o", "deep/build/a.o",
          "file/build", "docs/a.pdf", "docs/sub/a.pdf", "docs/x.tmp", "docs/a/b/c.tmp", "docs/read.md", "docs/deeper/read.md",
          "docs/deeper/more.txt", "cache/x", "deep/cache/y", "a/z", "a/b/z", "a/b/c/z", "b/a/z", "logs/one", "logs/two/three",
          "#sharp", "!bang", "space", "space ", "kept", "kept ", "tab", "tab\t", "bin/x", "Bin/x", "BIN/x", "xa.dat", "x1.dat",
          "q1.dat", "q12.dat", "one.pyc", "one.pyd", "7x", "ax", "]odd", "-odd", "zodd", "[a-", "back\\slash", "sub/file",
          "deep/er/x", "x/deep/er/x", "foo1bar2baz", "foobarbaz", "foobar", "afoo", "x/bfoo", "foo", "middle", "midXXdle",
          "mid/dle", "anchored/x", "anchored/keep", "anchored/sub/keep", "x/anchored/y", "crlf.txt", "été.txt", "ete.txt",
          "only/x", "x/only/y", "only2", "nothing/a/b", "nothing/c", "a/b/c/d", "a/d", "trail/x/y", "trail/z", "web/dist/a.js",
          "web/src/dist/a.js", "web/node_modules/p/i.js", "web/src/node_modules/i.js", "web/important.log", "web/src/important.log",
          "web/other.log", "web/a.map", "web/keep.map", "web/src/keep.map", "web/src/b.map", "web/src/x/y/z", "web/src/x/q",
          "secret.txt", "secret.pub", "deep/secret/x", "other.pub", "line\nbreak.log", "with space.txt", "x[!0-9].dat"}) {
        project.write(name);
    }
    fs::create_symlink("deep", project.path / "linked");
    fs::create_symlink("docs", project.path / "build2");
    fs::create_directory(project.path / "empty");
    check_like_git(project, 70);
}

TEST_CASE("patterns nobody thought of mean the same as in Git") {
    const Project project;
    REQUIRE(git(project.path, {"init", "-q"}).code == 0);
    std::mt19937 dice(20261230);
    const auto pick = [&dice](const std::vector<const char*>& from) { return std::string(from[dice() % from.size()]); };
    const std::vector<const char*> pieces = {"a", "b", "ab", "c", "*", "**", "?", "/", "/", "/", "[ab]", "[!a]", "[^b-c]", "\\a", "\\*", ".", "a*b", "/**/", "**/", "/**"};
    for (int number = 0; number < 150; ++number) {
        const std::string folder = "t" + std::to_string(number) + "/";
        std::string rules;
        for (unsigned line = 0; line <= dice() % 3; ++line) {
            if (dice() % 5 == 0) rules += "!";
            for (unsigned piece = 0; piece <= dice() % 5; ++piece) rules += pick(pieces);
            rules += "\n";
        }
        project.write(folder + ".gitignore", rules);
        for (const char* name : {"a/a/b", "a/b/c", "a/ab", "a/c/ab/a", "ab/a", "ab/b.a", "b", "c/a/a", "c/c", "c/b/ab", "aab", "a.b", "*", "cb"}) {
            project.write(folder + name, "");
        }
    }
    check_like_git(project, 300);
}

TEST_CASE("the list of the person for all projects counts too") {
    const Project project;
    REQUIRE(git(project.path, {"init", "-q"}).code == 0);
    project.write("a.swp");
    project.write("b.swp");
    project.write("own.tmp");
    project.write(".gitignore", "!b.swp\n");
    REQUIRE(platform::write_file(project.outside / "config/git/ignore", "*.swp\n"));
    check_like_git(project);
    CHECK(hidden_for_us(project) == std::set<std::string>{"a.swp"});
    REQUIRE(platform::write_file(project.outside / "my-list", "*.tmp\n"));
    REQUIRE(platform::write_file(project.outside / ".gitconfig", "[core]\n\texcludesFile = ~/my-list\n"));
    check_like_git(project);
    CHECK(hidden_for_us(project) == std::set<std::string>{"own.tmp"});
}

TEST_CASE("opening a folder inside a repository follows the rules above it") {
    const Project project;
    REQUIRE(git(project.path, {"init", "-q"}).code == 0);
    project.write(".gitignore", "*.log\n/web/old/\nmade/\n");
    project.write("web/a.log");
    project.write("web/old/x.ts");
    project.write("web/new/x.ts");
    project.write("made/x.ts");
    const auto listed = [](const fs::path& folder) {
        std::string out;
        for (const Entry& entry : read_folder(folder.string(), Rules::above(folder.string(), {})).entries) {
            out += (entry.ignored ? "-" : "+") + entry.name + " ";
        }
        return out;
    };
    CHECK(listed(project.path / "web") == "+new -old -a.log ");
    // Somebody who opens a hidden folder wants to see what is in it.
    CHECK(listed(project.path / "made") == "+x.ts ");
}

TEST_CASE("a repository inside the folder has its own rules") {
    const Project project;
    REQUIRE(git(project.path, {"init", "-q"}).code == 0);
    project.write(".gitignore", "*.txt\n");
    project.write("inner/a.txt");
    project.write("inner/b.md");
    REQUIRE(git(project.path / "inner", {"init", "-q"}).code == 0);
    project.write("inner/.gitignore", "*.md\n");
    CHECK(hidden_for_us(project) == std::set<std::string>{"inner/b.md"});
}

TEST_CASE("without any .gitignore the usual heavy folders are left out") {
    const Project project;
    project.write("node_modules/p/i.js");
    project.write("web/.venv/bin/x");
    project.write("web/target");
    project.write("src/a.js");
    CHECK(hidden_for_us(project) == std::set<std::string>{"node_modules", "node_modules/p", "node_modules/p/i.js", "web/.venv",
                                                          "web/.venv/bin", "web/.venv/bin/x"});
    project.write(".gitignore", "*.log\n");
    CHECK(hidden_for_us(project).empty());
}
