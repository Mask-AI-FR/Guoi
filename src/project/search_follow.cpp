// Keeps the results true when files change after the search: on disk, and in the
// window while somebody types.
#include "platform/tasks.hpp"
#include "project/contents.hpp"
#include "project/listing.hpp"
#include "project/only_in.hpp"
#include "project/search_state.hpp"

#include <algorithm>
#include <string_view>

namespace guoi::project {

namespace {

// With more changed files than this a whole new search is the shorter way.
constexpr std::size_t kMostAgain = 200;

struct Changed {
    std::string path;
    std::optional<Left> own; // as this view left it
    std::optional<text::Text> open;
};

using HitsOfFiles = std::unordered_map<std::string, std::vector<Hit>>;

std::vector<Hit> hits_now(const Changed& file, const text::SearchFor& wanted, std::size_t most) {
    Contents contents;
    if (file.open) contents.text = file.open->str();
    else contents = read_contents(file.path);
    if (file.own && file.own->text == number_of(contents.text)) return *file.own->hits;
    // A file that is gone, or became something else, has no text and so no matches.
    return hits_in(contents.text, wanted, most);
}

// Changed files that are not in the list, and what would bring them there.
struct Newcomers {
    std::vector<Changed> files;
    text::SearchFor wanted;
    OnlyIn only_in;
    std::string root;

    // `all` are the files of the project. What .gitignore hides is not among them.
    [[nodiscard]] bool one_belongs(const std::vector<std::string>& all) const {
        std::unordered_map<std::string_view, const Changed*> by_path;
        for (const Changed& file : files) {
            // An open file comes with every key, so its words are looked at
            // before all the names of the project.
            if (!file.open || !hits_now(file, wanted, 1).empty()) by_path.emplace(file.path, &file);
        }
        if (by_path.empty()) return false;
        return std::ranges::any_of(all, [&](const std::string& path) {
            const auto found = by_path.find(path);
            return found != by_path.end() && only_in.takes(from_root(path, root)) && !hits_now(*found->second, wanted, 1).empty();
        });
    }
};

std::vector<Changed> with_texts(const std::vector<std::string>& paths, const std::unordered_map<std::string, Left>& own_files, const SearchView::Hooks& hooks) {
    std::vector<Changed> out;
    for (const std::string& path : paths) {
        const auto own = own_files.find(path);
        out.push_back({path, own == own_files.end() ? std::nullopt : std::optional(own->second), hooks.open_text ? hooks.open_text(path) : std::nullopt});
    }
    return out;
}

} // namespace

void SearchView::State::files_changed(const std::vector<std::string>& paths) {
    if (question.wanted.words.empty() || all_changed) return;
    for (const std::string& path : paths) {
        if (path.find("/.git/") == std::string::npos) changed_paths.insert(path);
    }
    all_changed = paths.empty() || changed_paths.size() > kMostAgain;
    // They may come for days without anybody looking at the results.
    if (all_changed) changed_paths.clear();
    if (all_changed || !changed_paths.empty()) platform::repaint(); // see follow_changes()
}

std::map<std::string, text::Text> SearchView::State::unsaved_texts() const {
    std::map<std::string, text::Text> out;
    if (!hooks.unsaved_files || !hooks.open_text) return out;
    for (const std::string& path : hooks.unsaved_files()) {
        if (auto text = hooks.open_text(path)) out.emplace(path, std::move(*text));
    }
    return out;
}

// Part of the drawing, because every key draws the window anyway. A file that is
// no longer unsaved was saved, closed or taken back, so it counts as changed too.
void SearchView::State::follow_typing() {
    std::map<std::string, text::Text> now = unsaved_texts();
    std::vector<std::string> changed;
    for (const auto& [path, text] : now) {
        const auto before = last_unsaved.find(path);
        if (before == last_unsaved.end() || !before->second.same_copy(text)) changed.push_back(path);
    }
    for (const auto& [path, text] : last_unsaved) {
        if (!now.contains(path)) changed.push_back(path);
    }
    last_unsaved = std::move(now);
    if (!changed.empty()) files_changed(changed); // none would mean "anything"
}

// Part of the drawing: while the results are not on screen nobody needs them.
void SearchView::State::follow_changes() {
    if (phase != Phase::resting || (!all_changed && changed_paths.empty())) return;
    // One look after the other: an older answer must never replace a newer one.
    if (looks > 0) return;
    if (all_changed && may_begin_again()) return ask_again();
    const std::vector<std::string> listed = changed_in_list();
    const std::vector<std::string> others(changed_paths.begin(), changed_paths.end());
    changed_paths.clear();
    all_changed = false;
    if (!listed.empty()) look_again(listed);
    // With too many matches there is no room for more.
    if (!others.empty() && may_begin_again() && answer.end == SearchRun::End::all_done) look_for_new(others);
}

// After "Stop", or when the pattern takes too long, nobody wants it all to begin
// again because of a change: then only the files of the list are looked at.
bool SearchView::State::may_begin_again() const {
    return !answer.cut_off && (answer.end == SearchRun::End::all_done || answer.end == SearchRun::End::too_many);
}

// The files of the list that changed, or that a folder took with it when it went.
std::vector<std::string> SearchView::State::changed_in_list() {
    const auto changed_above = [this](std::string folder) {
        while (folder.size() > index.root().size() && !changed_paths.contains(folder)) folder = parent_of(folder);
        return folder.size() > index.root().size();
    };
    std::vector<std::string> out;
    std::string folder;
    bool folder_changed = false;
    for (const FileHits& file : answer.results.files()) {
        // Files of one folder stand together, so each folder is looked at once.
        if (const std::string its_folder = parent_of(file.path); its_folder != folder) {
            folder = its_folder;
            folder_changed = changed_above(folder);
        }
        if (changed_paths.erase(file.path) > 0 || folder_changed || all_changed) out.push_back(file.path);
    }
    return out;
}

void SearchView::State::look_again(const std::vector<std::string>& files) {
    ++looks;
    platform::in_background(
        [changed = with_texts(files, own_files, hooks), wanted = answer.question.wanted] {
            HitsOfFiles out;
            for (const Changed& file : changed) out[file.path] = hits_now(file, wanted, SearchRun::kMostHits);
            return out;
        },
        [weak = weak_from_this(), mine = turn, files](HitsOfFiles now) {
            const auto state = weak.lock();
            if (!state) return;
            --state->looks;
            // Something else began meanwhile. These files have their turn after it.
            if (state->turn != mine) return state->files_changed(files);
            state->change_answer([&] { state->answer.results.change(std::move(now)); });
            platform::repaint();
            // A list that was full has room now, or too many matches came.
            const std::size_t hits = state->answer.results.hits();
            const bool full = state->answer.end == SearchRun::End::too_many;
            if (state->may_begin_again() && (full ? hits < SearchRun::kMostHits : hits > SearchRun::kMostHits)) state->ask_again();
        });
}

// Files that had no match before, or were not there. When one has a match now,
// everything is searched again: only that knows where in the list it belongs.
void SearchView::State::look_for_new(const std::vector<std::string>& paths) {
    ++looks;
    const Question& asked = answer.question;
    const auto newcomers = std::make_shared<const Newcomers>(with_texts(paths, own_files, hooks), asked.wanted,
                                                             OnlyIn(asked.only_in, index.root()), index.root());
    index.list_files([weak = weak_from_this(), mine = turn, newcomers, paths](std::shared_ptr<const std::vector<std::string>> all) {
        platform::in_background([newcomers, all] { return newcomers->one_belongs(*all); },
                                [weak, mine, paths](bool belongs) {
                                    const auto state = weak.lock();
                                    if (!state) return;
                                    --state->looks;
                                    if (state->turn != mine) return state->files_changed(paths);
                                    if (belongs) return state->ask_again();
                                    if (!state->changed_paths.empty() || state->all_changed) platform::repaint();
                                });
    });
}

} // namespace guoi::project
