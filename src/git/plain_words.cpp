#include "git/plain_words.hpp"

#include "text/columns.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <span>

namespace guoi::git {

namespace {

// A few words of Git's, and what they mean. {files} are the files Git names,
// {place} is the server, {said} the rest of what was said.
struct Meaning {
    std::string_view sign;
    std::string_view words;
    Next next = Next::none;
};

constexpr std::array kAlways = {
    Meaning{"index.lock': File exists", "Another program uses Git in this folder. Wait a moment, then try again. When that never helps, delete the file .git/index.lock."},
    Meaning{"detected dubious ownership", "This folder belongs to another user of this computer, so Git does not open it."},
    Meaning{"not a git repository", "Git does not know this folder any more."},
    Meaning{"bad config", "The settings of Git cannot be read. Git says: {said}"},
    Meaning{"No space left on device", "The disk is full."},
    Meaning{"insufficient permission", "You may not change the Git folder of this project."},
};

constexpr std::array kCommitting = {
    Meaning{"nothing to commit", "Nothing to commit. These files are already saved."},
    Meaning{"nothing added to commit", "Nothing to commit. These files are already saved."},
    Meaning{"no changes added", "Nothing to commit. These files are already saved."},
    Meaning{"tell me who you are", "Git needs your name and e-mail first."},
    Meaning{"empty ident name", "Git needs your name and e-mail first."},
    Meaning{"failed to sign", "Your commits are signed, and signing did not work. Open the terminal and run git commit once."},
    Meaning{"unmerged files", "Some files are still in conflict. Open them, choose what stays, then commit."},
};

constexpr std::array kFinishing = {
    Meaning{"untracked working tree files would be overwritten", "{files} is new here, and the next commit brings a file with the same name. Move yours to another place first."},
    Meaning{"would be overwritten by", "You changed {files}, and the next commit changes it too. Commit your changes first."},
};

constexpr std::array kSwitching = {
    Meaning{"untracked working tree files would be overwritten", "{files} is new here, and that branch has a file with the same name. Commit or move yours first.", Next::commit},
    Meaning{"would be overwritten by checkout", "You changed {files}, and it is different in that branch. Commit your changes first, then switch.", Next::commit},
    Meaning{"would be overwritten by merge", "You changed {files}, and it is different in that branch. Commit your changes first, then switch.", Next::commit},
    Meaning{"already checked out at", "That branch is open in another folder of this computer."},
    Meaning{"already used by worktree", "That branch is open in another folder of this computer."},
    Meaning{"while merging", "A merge is not finished. Commit it or give it up first."},
    Meaning{"while rebasing", "Something is not finished here. Finish it or give it up first."},
    Meaning{"while cherry-picking", "Something is not finished here. Finish it or give it up first."},
    Meaning{"while reverting", "Something is not finished here. Finish it or give it up first."},
    Meaning{"resolve your current index first", "Some files are still in conflict. Open them, choose what stays, then commit."},
    Meaning{"already exists", "There is already a branch with this name."},
    Meaning{"not a valid branch name", "A branch cannot have this name. Use letters, numbers and dashes."},
    Meaning{"invalid reference", "There is no branch with this name any more."},
};

// Push and pull talk to the same servers, and these fail the same way.
constexpr std::array kServer = {
    Meaning{"could not read Username", "{place} does not know who you are. Open the terminal and run {command} once."},
    Meaning{"could not read Password", "{place} does not know who you are. Open the terminal and run {command} once."},
    Meaning{"Authentication failed", "{place} refused your name or password. Open the terminal and run {command} once."},
    Meaning{"Permission denied (", "{place} did not accept your key. Open the terminal and run {command} once."},
    Meaning{"Host key verification failed", "This computer never talked to {place} before. Open the terminal and run {command} once."},
    Meaning{"Could not resolve host", "{place} cannot be reached. Check the internet, then try again."},
    Meaning{"name resolution", "{place} cannot be reached. Check the internet, then try again."},
    Meaning{"Connection timed out", "{place} does not answer. Check the internet, then try again."},
    Meaning{"Connection refused", "{place} does not answer. Try again later."},
    Meaning{"Network is unreachable", "{place} cannot be reached. Check the internet, then try again."},
    Meaning{"Failed to connect", "{place} cannot be reached. Check the internet, then try again."},
    Meaning{"No route to host", "{place} cannot be reached. Check the internet, then try again."},
    Meaning{"error: 403", "You may read this project on {place}, but not push to it."},
    Meaning{"Repository not found", "{place} does not have this project, or you may not see it."},
    Meaning{"does not appear to be a git repository", "{place} does not have this project any more."},
    Meaning{"' not found", "{place} does not have this project, or you may not see it."},
};

constexpr std::array kPushing = {
    Meaning{"(fetch first)", "Somebody pushed before you. Get the new commits first, then push again.", Next::pull},
    Meaning{"(non-fast-forward)", "Somebody pushed before you. Get the new commits first, then push again.", Next::pull},
    Meaning{"PUSH PROTECTION", "{place} found a password or key in your commits and refused them. Take it out of the files, then commit and push again."},
    Meaning{"exceeds GitHub's file size limit", "One of your files is too big for {place}, which takes 100 MB at most."},
    Meaning{"rotected branch", "{place} does not take commits for this branch directly. Make a new branch and push that one.", Next::make_branch},
    Meaning{"[remote rejected]", "{place} refused the commits. It says: {said}"},
    Meaning{"pre-push", "A check of this project stopped the push. It says: {said}"},
};

constexpr std::array kPulling = {
    Meaning{"untracked working tree files would be overwritten", "{files} is new here, and the new commits bring a file with the same name. Commit or move yours first.", Next::commit},
    Meaning{"would be overwritten by merge", "You changed {files}, and the new commits change it too. Commit your changes first, then try again.", Next::commit},
    Meaning{"cannot pull with rebase", "Commit your changes first, then get the new commits.", Next::commit},
    Meaning{"Not possible to fast-forward", "You and somebody else both made commits, and Git is set to never join them by itself. Open the terminal to choose."},
    Meaning{"unrelated histories", "The project on {place} is a different one. Nothing was changed here."},
    Meaning{"couldn't find remote ref", "This branch does not exist on {place} any more."},
    Meaning{"no such ref was fetched", "This branch does not exist on {place} any more."},
    Meaning{"unmerged files", "Some files are still in conflict. Open them, choose what stays, then commit."},
    Meaning{"have not concluded your merge", "A merge is not finished. Commit it or give it up first."},
};

void replace_all(std::string& text, std::string_view what, std::string_view with) {
    for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + with.size())) text.replace(at, what.size(), with);
}

template <class Visit>
void each_line(std::string_view text, Visit&& visit) {
    while (!text.empty()) {
        const std::size_t end = std::min(text.find('\n'), text.size());
        visit(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
}

// Git lists the files it speaks of on lines that start with a tab.
std::vector<std::string> named_files(std::string_view errors) {
    std::vector<std::string> out;
    each_line(errors, [&out](std::string_view line) {
        if (line.starts_with('\t') && line.size() > 1) out.emplace_back(line.substr(1));
    });
    return out;
}

const Meaning* meaning_in(std::span<const Meaning> meanings, std::string_view text) {
    const auto found = std::find_if(meanings.begin(), meanings.end(), [text](const Meaning& meaning) { return text.find(meaning.sign) != std::string_view::npos; });
    return found == meanings.end() ? nullptr : &*found;
}

const Meaning* find_meaning(Doing doing, std::string_view text) {
    if (const Meaning* found = meaning_in(kAlways, text)) return found;
    switch (doing) {
    case Doing::committing: return meaning_in(kCommitting, text);
    case Doing::finishing:
        if (const Meaning* found = meaning_in(kFinishing, text)) return found;
        return meaning_in(kCommitting, text);
    case Doing::switching: case Doing::branching: return meaning_in(kSwitching, text);
    case Doing::pushing:
        if (const Meaning* found = meaning_in(kPushing, text)) return found;
        return meaning_in(kServer, text);
    case Doing::pulling:
        if (const Meaning* found = meaning_in(kPulling, text)) return found;
        return meaning_in(kServer, text);
    case Doing::looking: case Doing::undoing: case Doing::creating: return nullptr;
    }
    return nullptr;
}

std::string_view what_failed(Doing doing) {
    switch (doing) {
    case Doing::looking: return "Git cannot read this folder. It says: ";
    case Doing::committing: return "The commit did not work. Git says: ";
    case Doing::undoing: return "The changes could not be undone. Git says: ";
    case Doing::switching: return "The branch could not be changed. Git says: ";
    case Doing::branching: return "The branch could not be made. Git says: ";
    case Doing::pushing: return "The push did not work. Git says: ";
    case Doing::pulling: return "The new commits could not be taken in. Git says: ";
    case Doing::finishing: return "This could not be finished. Git says: ";
    case Doing::creating: return "Git could not start here. It says: ";
    }
    return "Git says: ";
}

bool is_noise(std::string_view line) {
    return line.empty() || line.starts_with("hint:") || line.starts_with("To ") || line.starts_with("From ") ||
           line.starts_with("Please ") || line.starts_with("Aborting") || line.find("failed to push some refs") != std::string_view::npos;
}

// What is left of a line on the screen: "Rebasing (2/9)" goes away when the next
// words are written over it.
std::string_view last_words(std::string_view line) {
    while (line.ends_with('\r')) line.remove_suffix(1);
    const std::size_t start = line.rfind('\r');
    return start == std::string_view::npos ? line : line.substr(start + 1);
}

std::string_view without_prefix(std::string_view line) {
    for (const std::string_view prefix : {"fatal: ", "error: ", "remote: ", "warning: "}) {
        if (line.starts_with(prefix)) line.remove_prefix(prefix.size());
    }
    while (!line.empty() && line.front() == ' ') line.remove_prefix(1);
    while (!line.empty() && line.back() == ' ') line.remove_suffix(1);
    return line;
}

} // namespace

Outcome failure(const Reply& reply, Doing doing, const std::string& place) {
    if (!reply.started) return {false, "Git is not installed on this computer. Install the package git, then open the folder again."};
    const std::string where = place.empty() ? "The server" : place;
    const bool on_the_net = doing == Doing::pushing || doing == Doing::pulling;
    if (reply.timed_out) return {false, on_the_net ? where + " took too long to answer. Try again later." : "Git took too long and was stopped."};
    const std::string all = reply.errors + "\n" + reply.output;
    const Meaning* found = find_meaning(doing, all);
    if (!found) return {false, std::string(what_failed(doing)) + said(reply.errors.empty() ? reply.output : reply.errors)};
    std::string out(found->words);
    const std::vector<std::string> files = named_files(all);
    // "{files} is" reads wrong for several files.
    if (files.size() > 1) {
        replace_all(out, "it is different", "they are different");
        replace_all(out, "{files} is new", "{files} are new");
        replace_all(out, "change it too", "change them too");
    }
    replace_all(out, "{files}", files.empty() ? "a file" : names(files));
    replace_all(out, "{place}", where);
    replace_all(out, "{command}", doing == Doing::pushing ? "git push" : "git pull");
    replace_all(out, "{said}", said(reply.errors));
    return {false, std::move(out), found->next};
}

std::string said(std::string_view errors) {
    constexpr int kMostLines = 3;
    constexpr std::size_t kLongest = 240;
    std::string out;
    int lines = 0;
    each_line(errors, [&](std::string_view whole) {
        const std::string_view line = last_words(whole);
        if (is_noise(line) || lines == kMostLines) return;
        const std::string_view plain = without_prefix(line);
        if (plain.empty()) return;
        if (!out.empty()) out += '\n';
        out += plain;
        ++lines;
    });
    // Before it is cut: half an address does not look like one any more.
    out = without_passwords(out);
    if (out.size() > kLongest) {
        std::size_t end = kLongest;
        while (end > 0 && (static_cast<unsigned char>(out[end]) & 0xC0) == 0x80) --end;
        out.resize(end);
        out += "…";
    }
    return out.empty() ? "nothing" : out;
}

std::string without_passwords(std::string_view text) {
    std::string out;
    while (true) {
        const std::size_t start = text.find("://");
        if (start == std::string_view::npos) return out += text;
        out += text.substr(0, start + 3);
        text.remove_prefix(start + 3);
        const std::string_view host = text.substr(0, text.find_first_of("/ \t\n\"'"));
        if (const std::size_t at = host.rfind('@'); at != std::string_view::npos) text.remove_prefix(at + 1);
    }
}

std::string name_of_place(std::string_view address) {
    const std::string clean = without_passwords(address);
    std::string_view host = clean;
    const std::size_t scheme = host.find("://");
    if (scheme != std::string_view::npos) host.remove_prefix(scheme + 3);
    const std::size_t end = host.find_first_of("/:");
    // A path has a slash before any colon, and no user or scheme.
    if (scheme == std::string_view::npos && (end == std::string_view::npos || host[end] == '/')) return {};
    if (clean.starts_with("file://")) return {};
    host = host.substr(0, end);
    if (const std::size_t at = host.rfind('@'); at != std::string_view::npos) host.remove_prefix(at + 1);
    if (host == "github.com") return "GitHub";
    if (host == "gitlab.com") return "GitLab";
    if (host == "bitbucket.org") return "Bitbucket";
    if (host == "codeberg.org") return "Codeberg";
    return std::string(host);
}

std::string printable(std::string_view name) {
    std::string out;
    for (std::size_t at = 0; at < name.size();) {
        const text::Decoded next = text::decode(name, at);
        const bool broken = next.codepoint == 0xFFFD || next.codepoint < 0x20 || next.codepoint == 0x7F;
        out += broken ? "\uFFFD" : std::string(name.substr(at, static_cast<std::size_t>(next.bytes)));
        at += static_cast<std::size_t>(std::max(next.bytes, 1));
    }
    return out;
}

std::string file_name(std::string_view path) {
    const std::size_t slash = path.rfind('/');
    return printable(slash == std::string_view::npos ? path : path.substr(slash + 1));
}

std::string count(int number, std::string_view one, std::string_view many) {
    return std::to_string(number) + " " + std::string(number == 1 ? one : many);
}

std::string names(const std::vector<std::string>& paths) {
    if (paths.empty()) return {};
    if (paths.size() == 1) return file_name(paths[0]);
    if (paths.size() == 2) return file_name(paths[0]) + " and " + file_name(paths[1]);
    return file_name(paths[0]) + ", " + file_name(paths[1]) + " and " + std::to_string(paths.size() - 2) + " more";
}

std::string words_for_undo(What what) {
    if (what == What::deleted) return "Bring back";
    return what == What::added ? "Move to the trash" : "Undo changes";
}

std::string how_to_solve(const std::vector<std::string>& paths, std::string_view then) {
    return std::string("Open ") + (paths.size() == 1 ? "it" : "them") + ", choose what stays, then " + std::string(then) + ".";
}

} // namespace guoi::git
