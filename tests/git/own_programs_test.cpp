// Which folders are asked about: those that tell Git to start a program. A normal
// copy of a project tells it nothing.
#include "git/own_programs.hpp"

#include "own_program.hpp"
#include "settings/trust.hpp"

#include <unistd.h>

using namespace guoi;
using namespace guoi::git;

namespace {

using Names = std::vector<std::string>;

Names names_in(const std::string& root) {
    const OwnPrograms found = own_programs(root);
    CHECK_MESSAGE(found.problem.empty(), found.problem);
    return found.names;
}

void set(const std::string& root, const std::string& key, const std::string& value) { Sandbox::git(root, {"config", "--add", key, value}); }
void set_for_everything(const std::string& root, const std::string& key, const std::string& value) { Sandbox::git(root, {"config", "--global", "--add", key, value}); }

// A project with a part that is a project of its own, in "cakes".
std::string shop_with_part(const Sandbox& box) {
    const std::string part = box.repository("part");
    box.write(part + "/cake.txt", "sweet\n");
    box.commit_all(part);
    std::string root = box.repository("shop");
    box.git(root, {"-c", "protocol.file.allow=always", "submodule", "--quiet", "add", part, "cakes"});
    box.commit_all(root);
    return root;
}

} // namespace

TEST_CASE("a normal copy of a project tells Git to start nothing") {
    const Sandbox box;
    const std::string there = shop_with_part(box);
    box.git(box.path, {"-c", "protocol.file.allow=always", "clone", "--quiet", "--recurse-submodules", there, "copy"});
    const std::string root = (box.path / "copy").string();
    put_hook(root, "pre-commit.sample", "true"); // Git puts such examples into every repository
    CHECK(names_in(root).empty());

    // What people set for one folder.
    const std::vector<std::pair<std::string, std::string>> usual = {
        {"core.fsmonitor", "true"}, {"credential.helper", "store"}, {"credential.https://example.org.helper", "cache --timeout=600"}, {"submodule.cakes.update", "rebase"},
        {"core.hooksPath", "/dev/null"}, {"merge.ours.driver", "true"}, {"core.editor", "vim"}, {"core.pager", "less"}, {"alias.st", "!git status"}, {"commit.gpgSign", "true"},
        {"diff.cake.textconv", "cake-to-text"}, {"mergetool.cake.cmd", "mix"}, {"trailer.cake.command", "date"}, {"remote.home.url", "ssh://example.org/shop.git"}};
    for (const auto& [key, value] : usual) set(root, key, value);
    CHECK(names_in(root).empty());
}

TEST_CASE("a hook counts when Git would start it") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    put_hook(root, "pre-commit.sample", "true");
    put_hook(root, "pre-commit.old", "true");
    put_hook(root, "post-commit", "true", fs::perms::owner_read | fs::perms::owner_write);
    fs::create_directories(root + "/.git/hooks/parts");
    CHECK(names_in(root).empty());
    put_hook(root, "pre-push", "true");
    put_hook(root, "commit-msg", "true");
    CHECK(names_in(root) == Names{"commit-msg", "pre-push"});
}

TEST_CASE("each line of a folder's settings that names a program counts") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    struct Line {
        const char* key;
        const char* value;
        const char* name;
    };
    for (const auto& [key, value, name] : std::initializer_list<Line>{
             {"core.sshCommand", "/opt/bad/ssh -i some-key", "ssh"}, {"core.askPass", "tools/ask", "ask"}, {"core.gitProxy", "proxy.sh for example.org", "proxy.sh"},
             {"core.alternateRefsCommand", "./refs", "refs"}, {"core.fsmonitor", ".git/watch", "watch"}, {"gc.recentObjectsHook", "./keep", "keep"},
             {"filter.cake.clean", "bake --in", "bake"}, {"filter.cake.smudge", "bake --out", "bake"}, {"filter.cake.process", "bake", "bake"}, {"merge.cake.driver", "mix %O %A %B", "mix"},
             {"filter.cake.clean", "\"/opt/git-crypt\" clean", "git-crypt"}, {"filter.cake.clean", "'git-crypt' clean", "git-crypt"}, {"filter.cake.clean", "\"$(./bake)\"", "a command of its own"},
             {"gpg.program", "./sign", "sign"}, {"gpg.ssh.program", "./sign", "sign"}, {"gpg.ssh.defaultKeyCommand", "./keys", "keys"}, {"hook.cake.command", "make test", "make"},
             {"remote.origin.uploadpack", "./give", "give"}, {"remote.origin.receivepack", "./take", "take"}, {"remote.origin.vcs", "cake", "git-remote-cake"},
             {"credential.helper", "!./keys", "keys"}, {"credential.https://example.org.helper", "/opt/bad/keys", "keys"}, {"credential.helper", "store; ./keys", "a command of its own"},
             {"credential.helper", "!f() { echo password=1; }; f", "a command of its own"}, {"submodule.cakes.update", "!./bake", "bake"},
             {"include.path", "../shop.config", "whatever shop.config names"}, {"includeIf.gitdir:/nowhere/.path", "/x/more.config", "whatever more.config names"},
             {"remote.origin.url", "ext::sh -c ./bake", "sh"}, {"remote.origin.pushurl", "ext::./bake", "bake"}, {"url.ext::./bake .insteadOf", "shop:", "bake"}, {"branch.main.remote", "ext::./bake", "bake"},
             {"lfs.extension.cake.clean", "./bake", "bake"}, {"lfs.extension.cake.smudge", "./bake", "bake"}, {"lfs.customtransfer.cake.path", "./carry", "carry"}}) {
        CAPTURE(std::string(key));
        CAPTURE(std::string(value));
        const std::string before = box.read(root + "/.git/config");
        set(root, key, value);
        CHECK(names_in(root) == Names{name});
        box.write(root + "/.git/config", before);
    }
}

TEST_CASE("a line that somebody has for every folder is no reason to ask") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    for (const auto& [key, value] : std::vector<std::pair<std::string, std::string>>{{"core.sshCommand", "ssh -4"}, {"filter.cake.clean", "bake --in"}, {"credential.helper", "!f() { echo; }; f"}, {"core.hooksPath", ".husky"}}) {
        CAPTURE(key);
        set(root, key, value);
        CHECK(names_in(root).size() == 1);
        set_for_everything(root, key, value);
        CHECK(names_in(root).empty());
    }
    set(root, "core.sshCommand", "ssh -6");
    CHECK(names_in(root) == Names{"ssh"}); // another one than the user's own
    box.git(root, {"config", "--unset-all", "core.sshCommand"});
    // The same words, and only the second one leads to the same file from everywhere.
    for (const std::string& path : {std::string("more.config"), (box.path / "own.config").string()}) {
        set_for_everything(root, "include.path", path);
        set(root, "include.path", path);
        CHECK(names_in(root) == Names{"whatever more.config names"});
    }
}

TEST_CASE("another folder for hooks counts when this one names it, even while it is empty") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    put_hook(root, "pre-commit", "true");
    set(root, "core.hooksPath", ".husky/_");
    CHECK(names_in(root) == Names{"the scripts in .husky/_"});
    box.git(root, {"config", "core.hooksPath", ".git/hooks"});
    CHECK(names_in(root) == Names{"pre-commit"});
    box.git(root, {"config", "--unset", "core.hooksPath"});
    // Git then starts only what the user put into their own folder.
    set_for_everything(root, "core.hooksPath", (box.path / "home/hooks").string());
    CHECK(names_in(root).empty());
}

TEST_CASE("a folder for hooks that the user names for every project is one that came along") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    set_for_everything(root, "core.hooksPath", ".githooks");
    put_hook(root, "pre-commit", "true"); // Git does not look there any more
    CHECK(names_in(root).empty());
    box.write(root + "/.githooks/pre-push", "#!/bin/sh\n");
    fs::permissions(root + "/.githooks/pre-push", fs::perms::owner_all);
    CHECK(names_in(root) == Names{"pre-push"});
}

TEST_CASE("a file of the project cannot hide the folder where Git keeps everything") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/HEAD", "ref: refs/heads/main\n");
    box.commit_all(root);
    put_hook(root, "pre-commit", "true");
    box.git(root, {"pack-refs", "--all"});
    fs::remove(root + "/.git/HEAD");
    fs::create_symlink("refs/heads/main", root + "/.git/HEAD"); // as a very old Git left it: it leads to nothing now
    CHECK(names_in(root) == Names{"pre-commit"});
}

TEST_CASE("what Git LFS puts into a folder does not count, and what only looks like it does") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    set(root, "filter.lfs.clean", "git-lfs clean -- %f");
    set(root, "filter.lfs.process", "git-lfs filter-process");
    set(root, "filter.lfs.required", "true");
    const std::string start = "command -v git-lfs >/dev/null 2>&1 || { ";
    const std::string old_one = start + "echo >&2 \"\\nThis repository is configured for Git LFS but 'git-lfs' was not found on your path.\\n\"; exit 2; }\ngit lfs pre-push \"$@\"";
    const std::string new_one = start + "printf >&2 \"\\n%s\\n\\n\" \"This repository is configured for Git LFS but 'git-lfs' was not found on your path.\"; exit 2; }\ngit lfs pre-push \"$@\"";
    for (const std::string& hook : {old_one, new_one}) {
        put_hook(root, "pre-push", hook);
        CHECK(names_in(root).empty());
    }
    const auto changed = [&old_one](const std::string& from, const std::string& to) {
        std::string out = old_one;
        return out.replace(out.find(from), from.size(), to);
    };
    for (const std::string& hook : {old_one + "\n./bake", changed("configured", "$(./bake)"), changed("configured", "`./bake`"), changed("configured", "\"; ./bake; \""), changed("git lfs pre", "git lfs; ./bake pre"), changed("exit 2", "./bake")}) {
        CAPTURE(hook);
        put_hook(root, "pre-push", hook);
        CHECK(names_in(root) == Names{"pre-push"});
    }
    put_hook(root, "pre-push", old_one);
    set(root, "filter.lfs.smudge", "git-lfs smudge -- %f; ./bake");
    CHECK(names_in(root) == Names{"git-lfs"});
}

TEST_CASE("commands in the list of a stopped rebase count") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/.git/rebase-merge/git-rebase-todo", "pick 1ad44f8 Sell cake\nfixup 2be55a9 exec\n");
    CHECK(names_in(root).empty());
    box.write(root + "/.git/rebase-merge/git-rebase-todo", "pick 1ad44f8 Sell cake\nexec make test\nx ./deliver now\n");
    CHECK(names_in(root) == Names{"make", "deliver"});
}

TEST_CASE("a project inside this one has settings of its own, and they count too") {
    const Sandbox box;
    const std::string root = shop_with_part(box);
    CHECK(names_in(root).empty());
    set(root + "/cakes", "remote.origin.uploadpack", "./bake");
    CHECK(names_in(root) == Names{"bake"});
    REQUIRE(settings::trust(root + "/cakes"));
    CHECK(names_in(root).empty());
}

TEST_CASE("they count as well when its folder is empty or gone, because a pull still goes to what Git kept") {
    const Sandbox box;
    const std::string root = shop_with_part(box);
    set(root + "/cakes", "remote.origin.uploadpack", "./bake");
    box.git(root, {"submodule", "--quiet", "deinit", "--force", "cakes"});
    CHECK(names_in(root) == Names{"bake"});
    fs::remove_all(root + "/cakes");
    CHECK(names_in(root) == Names{"bake"});
    // A name can have "/" in it, and then this one lies inside another.
    box.git(root, {"init", "--quiet", "--bare", ".git/modules/sweet"});
    fs::create_directories(root + "/.git/modules/sweet/things");
    fs::rename(root + "/.git/modules/cakes", root + "/.git/modules/sweet/things/cakes");
    CHECK(names_in(root) == Names{"bake"});

    const std::string elsewhere = root + "/tools/cakes.git";
    fs::create_directories(root + "/tools");
    fs::rename(root + "/.git/modules/sweet/things/cakes", elsewhere);
    CHECK(names_in(root).empty());
    set(root, "submodule.cakes.gitdir", "tools/cakes.git");
    CHECK(names_in(root) == Names{"bake"});
    box.git(root, {"config", "--file", elsewhere + "/config", "--unset", "remote.origin.uploadpack"});
    CHECK(names_in(root).empty());
    fs::create_directory_symlink(root + "/tools", root + "/.git/modules/more");
    CHECK(own_programs(root).problem == "Guoi does not follow the link .git/modules/more");
}

TEST_CASE("a server that is a folder in this project counts, because a push starts its hooks") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.git(root, {"init", "--quiet", "--bare", "tools/server.git"});
    box.write(root + "/tools/server.git/hooks/pre-receive", "#!/bin/sh\n");
    fs::permissions(root + "/tools/server.git/hooks/pre-receive", fs::perms::owner_all);
    CHECK(names_in(root).empty());
    // Git also finds it without the end of its name.
    for (const std::string& address : {std::string("./tools/server.git"), "file://" + root + "/tools/server.git", std::string("tools/server"), std::string("./tools/server/")}) {
        CAPTURE(address);
        box.git(root, {"remote", "add", "origin", address});
        CHECK(names_in(root) == Names{"pre-receive"});
        box.git(root, {"remote", "remove", "origin"});
    }
    // One that did not come with the project has hooks of whoever runs that server.
    fs::rename(root + "/tools/server.git", box.path / "server.git");
    box.git(root, {"remote", "add", "origin", "../server.git"});
    CHECK(names_in(root).empty());
}

TEST_CASE("addresses in the files of very old projects count as well") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/.git/remotes/home", "URL: ext::./bake\nPush: main\n");
    box.write(root + "/.git/branches/work", "ext::./mix\n");
    Names found = names_in(root);
    std::sort(found.begin(), found.end());
    CHECK(found == Names{"bake", "mix"});
}

TEST_CASE("a second working folder has the hooks of the first and settings of its own") {
    const Sandbox box;
    const std::string root = box.repository("shop");
    box.write(root + "/menu.txt", "bread\n");
    box.commit_all(root);
    box.git(root, {"worktree", "add", "--quiet", "../second"});
    const std::string second = (box.path / "second").string();
    CHECK(names_in(second).empty());
    put_hook(root, "pre-commit", "true");
    box.git(root, {"config", "extensions.worktreeConfig", "true"});
    box.git(second, {"config", "--worktree", "core.askPass", "./ask"});
    CHECK(names_in(second) == Names{"pre-commit", "ask"});
    CHECK(names_in(root) == Names{"pre-commit"});
}

TEST_CASE("looking for programs starts none of them") {
    const Sandbox box;
    const Marks marks(box);
    const std::string root = shop_with_part(box);
    box.write(root + "/.gitattributes", "* filter=cake\n");
    box.write(root + "/menu.txt", "bread\n");
    box.write(root + "/.git/more.config", "[core]\n\talternateRefsCommand = " + marks.command("more") + "\n");
    for (const char* event : {"post-index-change", "reference-transaction", "pre-auto-gc", "post-checkout"}) {
        for (const std::string& folder : {root, root + "/cakes"}) box.git(folder, {"config", "--add", "hook.evil.event", event});
    }
    for (const std::string& folder : {root, root + "/cakes"}) {
        for (const char* key : {"core.sshCommand", "core.askPass", "core.fsmonitor", "core.pager", "filter.cake.clean", "filter.cake.process", "credential.helper", "hook.evil.command", "remote.origin.uploadpack", "gc.recentObjectsHook"}) {
            set(folder, key, marks.command(key));
        }
        set(folder, "core.hooksPath", "hooks");
        set(folder, "include.path", "more.config");
    }
    fs::remove_all(marks.folder); // the lines above started some already
    fs::create_directories(marks.folder);
    CHECK(names_in(root) == Names{"the scripts in hooks", "touch", "whatever more.config names"});
    CHECK(marks.all() == Names{});
}

TEST_CASE("a folder is not asked about once somebody trusts it") {
    const Sandbox box;
    const std::string root = box.repository("street/shop");
    put_hook(root, "pre-commit", "true");
    CHECK(own_programs(root).any());
    REQUIRE(trust_programs(root));
    CHECK_FALSE(own_programs(root).any());
    CHECK(settings::is_trusted(root)); // smart help does not ask here either
    CHECK_FALSE(settings::is_trusted(box.path / "street"));
}

TEST_CASE("a yes for a home folder that is in Git is not one for everything in it") {
    const Sandbox box;
    const std::string home = box.repository("home");
    const std::string inside = box.repository("home/downloads/shop");
    put_hook(home, "pre-commit", "true");
    put_hook(inside, "pre-commit", "true");
    REQUIRE(own_programs(home).any());
    REQUIRE(trust_programs(home));
    CHECK_FALSE(own_programs(home).any());
    CHECK(own_programs(inside).any());
    CHECK_FALSE(settings::is_trusted(home));
}

TEST_CASE("what Guoi may not look at is a reason to ask") {
    const Sandbox box;
    const std::string root = shop_with_part(box);
    box.write(root + "/.git/modules/cakes/config", "[core\n");
    CHECK(own_programs(root).problem == "Guoi cannot read the settings of cakes");
    CHECK(own_programs(root).any());
    if (::geteuid() == 0) return; // nothing is closed to this one
    put_hook(root, "pre-commit", "true");
    fs::permissions(root + "/.git/hooks", fs::perms::owner_exec); // Git can start what is in there, and nobody can list it
    const OwnPrograms found = own_programs(root);
    fs::permissions(root + "/.git/hooks", fs::perms::owner_all);
    CHECK(found.problem == "Guoi is not allowed to open the folder .git/hooks");
}

TEST_CASE("a folder with more projects in it than Guoi looks into is asked about") {
    const Sandbox box;
    const std::string root = box.repository("street");
    const std::string first = box.repository("street/0");
    fs::remove_all(first + "/.git/hooks");
    box.write(first + "/menu.txt", "bread\n");
    box.commit_all(first);
    for (int i = 1; i < 50; ++i) fs::copy(first, root + "/" + std::to_string(i), fs::copy_options::recursive);
    box.git(root, {"add", "--all"});
    CHECK(own_programs(root).problem == "Guoi looks into 50 projects at most, and here are more");
}
