#include "git/git_command.hpp"
#include "git/plain_words.hpp"
#include "git/work.hpp"
#include "text/columns.hpp"

#include <algorithm>

namespace guoi::git {

namespace {

// "refs/remotes/origin/feature/a" -> {"feature/a", "origin"}. Names of servers
// may have a slash in them too, so the known ones are tried first.
Branch from_server(std::string_view ref, const std::vector<std::string>& remotes) {
    for (const std::string& remote : remotes) {
        if (ref.size() > remote.size() + 1 && ref.starts_with(remote) && ref[remote.size()] == '/') return {std::string(ref.substr(remote.size() + 1)), remote};
    }
    const std::size_t slash = ref.find('/');
    return slash == std::string_view::npos ? Branch{} : Branch{std::string(ref.substr(slash + 1)), std::string(ref.substr(0, slash))};
}

// Git takes no spaces in a name, and none of these signs.
bool is_refused(char32_t codepoint, std::string_view sign) {
    constexpr std::string_view kRefused = "~^:?*[]\\\"'{}@";
    return codepoint <= 0x20 || codepoint == 0x7F || codepoint == 0xFFFD || sign.find_first_of(kRefused) != std::string_view::npos;
}

// Nor two dots or two slashes in a row, nor a dash or a dot where a part begins.
bool may_follow(char last, char next) {
    if (next == '-') return last != '-' && last != '/';
    if (next == '.') return last != '.' && last != '/';
    return next != '/' || last != '/';
}

} // namespace

std::vector<Branch> list_branches(const std::string& root) {
    // The last order counts first. Branches of the same age stand as people
    // count: step-9 before step-10.
    const Reply reply = look(root, {.words = {"for-each-ref", "--sort=version:refname", "--sort=-committerdate", "--format=%(refname) %(symref)", "refs/heads", "refs/remotes"}});
    // Nothing to choose from is what the menu can show when Git cannot answer.
    if (!good(reply)) return {};
    const std::vector<std::string> remotes = Settings::of(root).remotes();
    std::vector<Branch> here;
    std::vector<Branch> elsewhere;
    std::string_view rest = reply.output;
    while (!rest.empty()) {
        const std::string_view line = rest.substr(0, rest.find('\n'));
        rest.remove_prefix(std::min(line.size() + 1, rest.size()));
        const std::string_view ref = line.substr(0, line.find(' '));
        const bool points_elsewhere = line.size() > ref.size() + 1; // origin/HEAD is another name for origin/main
        constexpr std::string_view kHere = "refs/heads/";
        constexpr std::string_view kServer = "refs/remotes/";
        if (ref.starts_with(kHere)) here.push_back({std::string(ref.substr(kHere.size())), {}});
        else if (ref.starts_with(kServer) && !points_elsewhere) elsewhere.push_back(from_server(ref.substr(kServer.size()), remotes));
    }
    for (Branch& branch : elsewhere) {
        const bool known = branch.name.empty() || std::any_of(here.begin(), here.end(), [&branch](const Branch& one) { return one.name == branch.name; });
        if (!known) here.push_back(std::move(branch));
    }
    return here;
}

Outcome switch_branch(const std::string& root, const std::string& branch) {
    const Reply reply = tell(root, {.words = {"-c", "core.quotePath=false", "switch", "--quiet", "--end-of-options", branch}, .seconds = 600});
    if (!good(reply)) return failure(reply, Doing::switching);
    return {true, "You are in " + branch + " now."};
}

Outcome make_branch(const std::string& root, const std::string& typed) {
    const std::string name = branch_name_from(typed);
    if (name.empty()) return {false, "Write a name for the branch first."};
    const Reply reply = tell(root, {.words = {"-c", "core.quotePath=false", "switch", "--quiet", "--no-track", "--create", name}});
    if (!good(reply)) return failure(reply, Doing::branching);
    return {true, "You are in the new branch " + name + " now."};
}

std::string branch_name_from(std::string_view typed) {
    std::string out;
    for (std::size_t at = 0; at < typed.size();) {
        const text::Decoded next = text::decode(typed, at);
        const std::string_view sign = typed.substr(at, static_cast<std::size_t>(std::max(next.bytes, 1)));
        at += sign.size();
        const char plain = is_refused(next.codepoint, sign) ? '-' : sign.size() == 1 ? sign[0] : '\0';
        if (!may_follow(out.empty() ? '/' : out.back(), plain)) continue;
        if (plain == '\0') out += sign;
        else out.push_back(plain);
    }
    while (!out.empty() && (out.back() == '-' || out.back() == '.' || out.back() == '/')) out.pop_back();
    constexpr std::string_view kLock = ".lock"; // Git keeps this ending for itself
    if (out.ends_with(kLock)) out.resize(out.size() - kLock.size());
    return out;
}

} // namespace guoi::git
