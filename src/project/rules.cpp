#include "project/rules.hpp"

#include "platform/files.hpp"
#include "platform/process.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string_view>
#include <system_error>
#include <utility>

namespace guoi::project {

namespace fs = std::filesystem;

namespace {

constexpr std::uintmax_t kLargestList = 1u << 20;

// Made by programs, big, and never what somebody looks for. Only used where no
// .gitignore says it better.
constexpr std::array<std::string_view, 27> kHeavy = {
    "node_modules", "bower_components", "target", "build", "dist", "out", "coverage", "venv", ".venv", "__pycache__",
    ".mypy_cache", ".pytest_cache", ".ruff_cache", ".tox", ".nox", ".next", ".nuxt", ".svelte-kit", ".turbo", ".parcel-cache",
    ".gradle", ".dart_tool", ".terraform", ".cache", "Pods", "DerivedData", "_build"};

std::string_view name_of(std::string_view path) { return path.substr(path.rfind('/') + 1); }

std::string parent_of(const std::string& path) { return fs::path(path).parent_path().string(); }

Patterns patterns_of(const fs::path& file) {
    // Fails open: a list that can not be read hides nothing.
    const auto bytes = platform::read_file(file, kLargestList);
    return bytes ? Patterns(*bytes) : Patterns();
}

std::string first_line(const fs::path& file) {
    const auto bytes = platform::read_file(file, kLargestList);
    return bytes ? bytes->substr(0, bytes->find_first_of("\r\n")) : std::string();
}

// Where a repository keeps its own things. A submodule or a second working
// folder has a small file there that says where they are.
fs::path git_folder(const std::string& folder) {
    fs::path git = fs::path(folder) / ".git";
    std::error_code error;
    if (fs::is_directory(git, error)) return git;
    constexpr std::string_view kPointer = "gitdir: ";
    const std::string line = first_line(git);
    if (!line.starts_with(kPointer)) return {};
    git = fs::path(folder) / line.substr(kPointer.size());
    const std::string shared = first_line(git / "commondir");
    return shared.empty() ? git : git / shared;
}

} // namespace

std::shared_ptr<const Rules::Level> Rules::level(const std::string& folder, Patterns patterns, std::shared_ptr<const Level> next) {
    if (patterns.empty()) return next;
    const std::size_t skip = folder == "/" ? 1 : folder.size() + 1;
    return std::make_shared<Level>(Level{skip, std::move(patterns), std::move(next)});
}

std::shared_ptr<Rules> Rules::fresh(const std::string& folder, std::shared_ptr<const Patterns> everywhere) {
    auto rules = std::make_shared<Rules>();
    rules->m_first = level(folder, *everywhere, nullptr);
    rules->m_everywhere = std::move(everywhere);
    return rules;
}

Rules::Marks Rules::marks_in(const std::string& folder) {
    std::error_code error;
    Marks marks;
    marks.gitignore = fs::is_regular_file(fs::symlink_status(fs::path(folder) / ".gitignore", error));
    marks.repository = fs::exists(fs::path(folder) / ".git", error);
    return marks;
}

RulesPtr Rules::inside(const std::string& folder, Marks marks) const {
    if (m_all || (!marks.gitignore && !marks.repository)) return shared_from_this();
    std::shared_ptr<Rules> rules;
    if (const fs::path git = marks.repository ? git_folder(folder) : fs::path(); !git.empty()) {
        // A repository does not care about the one around it.
        rules = fresh(folder, m_everywhere);
        rules->m_first = level(folder, patterns_of(git / "info/exclude"), rules->m_first);
    } else {
        rules = std::make_shared<Rules>(*this);
    }
    if (marks.gitignore) {
        rules->m_first = level(folder, patterns_of(fs::path(folder) / ".gitignore"), rules->m_first);
        rules->m_any_gitignore = true;
    }
    return rules;
}

RulesPtr Rules::hidden() const {
    auto rules = std::make_shared<Rules>(*this);
    rules->m_all = true;
    return rules;
}

bool Rules::hides(const std::string& path, bool folder) const {
    if (m_all) return true;
    for (const Level* one = m_first.get(); one; one = one->next.get()) {
        const auto verdict = one->patterns.decide(std::string_view(path).substr(one->skip), folder);
        if (verdict != Patterns::Verdict::nothing) return verdict == Patterns::Verdict::hide;
    }
    return folder && !m_any_gitignore && std::find(kHeavy.begin(), kHeavy.end(), name_of(path)) != kHeavy.end();
}

RulesPtr Rules::above(const std::string& folder, Patterns everywhere) {
    const auto shared = std::make_shared<const Patterns>(std::move(everywhere));
    const RulesPtr alone = fresh(folder, shared);
    std::string top = parent_of(folder);
    while (top != "/" && !top.empty() && !marks_in(top).repository) top = parent_of(top);
    if (top.empty() || !marks_in(top).repository || folder == top) return alone;
    const RulesPtr around = above(fresh(top, shared), top, folder);
    // Opening a hidden folder on purpose means that its files are wanted.
    return around->m_all ? alone : around;
}

RulesPtr Rules::above(const RulesPtr& top, const std::string& root, const std::string& folder) {
    if (!folder.starts_with(root)) return top;
    RulesPtr rules = top;
    std::string at = root;
    while (at.size() < folder.size()) {
        rules = rules->inside(at, marks_in(at));
        const std::size_t start = at == "/" ? 1 : at.size() + 1;
        at = folder.substr(0, folder.find('/', start));
        if (rules->hides(at, true)) return rules->hidden();
    }
    return rules;
}

Patterns patterns_everywhere() {
    platform::Command command;
    // Only the user's own settings: a downloaded folder has no say here.
    command.words = {"git", "config", "--global", "--path", "--get", "core.excludesFile"};
    command.folder = "/";
    const platform::Finished git = platform::run(command, 5);
    const std::string chosen = git.output.substr(0, git.output.find('\n'));
    if (git.started && git.code == 0 && !chosen.empty()) return patterns_of(chosen);
    const char* config = std::getenv("XDG_CONFIG_HOME");
    const fs::path folder = config && *config == '/' ? fs::path(config) : platform::home_folder() / ".config";
    return patterns_of(folder / "git/ignore");
}

} // namespace guoi::project
