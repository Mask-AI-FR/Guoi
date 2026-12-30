// What a stranger can leave in a folder: programs that Git starts by itself. Here
// each of them only leaves a file, so a test sees which ones ran.
#pragma once

#include "sandbox.hpp"

namespace guoi::git {

struct Marks {
    fs::path folder;

    explicit Marks(const Sandbox& box) : folder(box.path / "ran") { fs::create_directories(folder); }
    [[nodiscard]] std::string command(const std::string& name) const { return "touch '" + (folder / name).string() + "'"; }
    // Those that ran.
    [[nodiscard]] std::vector<std::string> all() const {
        std::vector<std::string> out;
        for (const auto& entry : fs::directory_iterator(folder)) out.push_back(entry.path().filename().string());
        std::sort(out.begin(), out.end());
        return out;
    }
};

inline void put_hook(const std::string& root, const std::string& name, const std::string& text, fs::perms rights = fs::perms::owner_all) {
    const fs::path hook = fs::path(root) / ".git/hooks" / name;
    Sandbox::write(hook, "#!/bin/sh\n" + text + "\n");
    fs::permissions(hook, rights);
}

} // namespace guoi::git
