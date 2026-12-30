#include "lsp/servers.hpp"

#include "lsp/project_folder.hpp"
#include "lsp/servers_state.hpp"
#include "platform/files.hpp"
#include "platform/process.hpp"
#include "platform/tasks.hpp"
#include "settings/trust.hpp"

#include <algorithm>

namespace guoi::lsp {

namespace {

constexpr float kIdle = 300; // seconds a server stays after its last file was closed

// What has to be trusted before a server may run parts of it: all that is open
// in the window, or only the one project when that would be a home folder.
std::string place_to_trust(const std::string& root, const std::string& project) {
    const std::string whole = project_folder(root, root, {});
    return whole.empty() ? project : whole;
}

// "{cache}" in an argument stands for a folder where the server may keep what it
// worked out about this one project.
void fill_in_cache(std::vector<std::string>& words, const std::string& id, const std::string& project) {
    constexpr std::string_view kCache = "{cache}";
    const std::string own = id + "-" + std::to_string(std::hash<std::string>{}(project));
    for (std::string& word : words) {
        const std::size_t at = word.find(kCache);
        if (at != std::string::npos) word.replace(at, kCache.size(), (platform::cache_folder() / "servers" / own).string());
    }
}

constexpr std::string_view kPackages = "{python packages}"; // in a list, stands for the folders where they are

json::Value with_packages(const json::Value& value, const std::vector<std::string>& packages) {
    if (value.is_object()) {
        json::Object out;
        for (const auto& [key, item] : value.members()) out.emplace_back(key, with_packages(item, packages));
        return out;
    }
    if (!value.is_array()) return value;
    json::Array out;
    for (const json::Value& item : value.items()) {
        if (item.as_string() != kPackages) {
            out.push_back(item);
            continue;
        }
        for (const std::string& folder : packages) out.emplace_back(folder);
    }
    return out;
}

struct Project {
    std::string folder;
    json::Value settings;
};

// The project of a file, and what the server has to know about it. A part of a
// bigger project that has packages of its own is a project of its own: the parts
// next to it have others.
Project project_of(const Recipe& recipe, const std::string& home, const std::string& root, const std::string& path) {
    Project out{project_folder(root, path, recipe.roots), {}};
    Packages packages;
    if (json::dump(recipe.settings).find(kPackages) != std::string::npos) packages = python_packages(root, path);
    if (packages.owner.size() > out.folder.size()) out.folder = std::move(packages.owner);
    out.settings = with_packages(with_home(recipe.settings, home), packages.folders);
    return out;
}

} // namespace

Servers::Impl::Impl(std::string folder, Hooks wanted, const std::vector<Recipe>& all) : root(std::move(folder)), hooks(std::move(wanted)), recipes(all) {
    for (const Recipe& recipe : recipes) slots[recipe.id].recipe = &recipe;
    if (!hooks.state_changed) hooks.state_changed = [] {};
}

Servers::Impl::Slot* Servers::Impl::slot_for(const syntax::Language& language) {
    const Recipe* recipe = recipe_for(recipes, language);
    return recipe ? &slots.at(recipe->id) : nullptr;
}

Servers::Impl::Slot* Servers::Impl::slot_by_id(const std::string& id) {
    const auto found = slots.find(id);
    return found == slots.end() ? nullptr : &found->second;
}

// ── starting and stopping ───────────────────────────────────────────────────

void Servers::Impl::wake(Slot& slot, const std::string& path) {
    if (std::exchange(slot.looking, true)) return;
    const auto look = [recipe = slot.recipe, project = root, path] {
        Found out;
        out.lacks = missing_need(*recipe);
        out.launch = find_server(*recipe, project);
        if (!out.launch) return out;
        Project own = project_of(*recipe, out.launch->home, project, path);
        if (!path.empty()) out.folder = std::move(own.folder);
        fill_in_cache(out.launch->words, recipe->id, out.folder);
        const std::string to_trust = recipe->runs.empty() ? std::string() : place_to_trust(project, out.folder);
        out.yes_count = settings::yes_count(); // before the look: a yes that comes during it starts another one
        if (!to_trust.empty() && !settings::is_trusted(to_trust)) out.asks = to_trust;
        out.options = with_home(recipe->options, out.launch->home);
        out.settings = std::move(own.settings);
        return out;
    };
    platform::in_background(look, [weak = weak_from_this(), id = slot.recipe->id](Found found) {
        if (const auto self = weak.lock()) self->start(self->slots.at(id), std::move(found));
    });
}

// What the program of a server is told to call. It may outlive this object for
// a moment, so nothing here holds on to it.
Client::Hooks Servers::Impl::hooks_for(const Slot& slot) {
    const auto weak = weak_from_this();
    Client::Hooks told;
    told.changed = [weak] {
        if (const auto self = weak.lock()) self->hooks.state_changed();
    };
    told.problems = [weak, id = slot.recipe->id](const std::string& path, std::vector<editor::Mark> marks) {
        if (const auto self = weak.lock()) self->set_problems(self->slots.at(id), path, std::move(marks));
    };
    told.apply = [weak](const std::vector<FileEdit>& edits) {
        const auto self = weak.lock();
        return self && self->hooks.apply && self->hooks.apply(edits);
    };
    told.open_texts = [weak] {
        const auto self = weak.lock();
        return self ? self->open_texts() : std::map<std::string, text::Text>();
    };
    return told;
}

void Servers::Impl::start(Slot& slot, Found found) {
    slot.looking = false;
    slot.looked = true;
    slot.looked_at = std::chrono::steady_clock::now();
    slot.launch = found.launch;
    slot.lacks = std::move(found.lacks);
    slot.asks = std::move(found.asks);
    slot.yes_count = found.yes_count;
    const auto wanted = std::any_of(files.begin(), files.end(), [&slot](const auto& file) { return file.second.slot == &slot; });
    if (slot.launch && slot.asks.empty() && enabled && wanted && !slot.client) {
        Client::Setup setup{slot.recipe->name, *slot.launch, std::move(found.options), std::move(found.settings), std::move(found.folder)};
        slot.client = std::make_shared<Client>(std::move(setup), hooks_for(slot));
        for (auto& [path, file] : files) {
            if (file.slot == &slot) open(path, file);
        }
        slot.client->start();
    }
    hooks.state_changed();
}

// Its project comes first. A server would judge the file by the packages of
// another one, and not look again when it hears about the right one.
void Servers::Impl::open(const std::string& path, OpenFile& file) {
    if (!file.slot || !file.slot->client) return;
    file.turn = ++turns;
    const auto look = [root = root, path, recipe = file.slot->recipe, home = file.slot->launch->home] {
        Project own = project_of(*recipe, home, root, path);
        // Without a yes for that one it helps with the single file only.
        if (!recipe->runs.empty() && !own.folder.empty() && !settings::is_trusted(place_to_trust(root, own.folder))) return Project{};
        return own;
    };
    platform::in_background(look, [weak = weak_from_this(), path, turn = file.turn](Project own) {
        if (const auto self = weak.lock()) self->open_in(path, turn, own.folder, std::move(own.settings));
    });
}

void Servers::Impl::open_in(const std::string& path, int turn, const std::string& folder, json::Value settings) {
    const auto file = files.find(path);
    if (file == files.end() || file->second.turn != turn) return; // closed, or opened once more
    const std::shared_ptr<Client> client = file->second.slot->client;
    if (!client) return;
    if (!folder.empty()) client->add_folder(folder, std::move(settings));
    client->open(path, file->second.language->id, file->second.text);
}

void Servers::Impl::drop(Slot& slot) {
    if (!slot.client) return;
    slot.client.reset();
    std::vector<std::string> gone;
    for (const auto& [path, recipe] : found_by) {
        if (recipe == slot.recipe) gone.push_back(path);
    }
    for (const std::string& path : gone) set_problems(slot, path, {});
}

void Servers::Impl::drop_when_idle(Slot& slot) {
    if (!slot.client || !slot.client->idle()) return;
    platform::after(kIdle, [weak = weak_from_this(), id = slot.recipe->id, client = std::weak_ptr(slot.client)] {
        const auto self = weak.lock();
        const auto waited = client.lock();
        if (self && waited && waited->idle() && self->slots.at(id).client == waited) self->drop(self->slots.at(id));
    });
}

void Servers::Impl::set_problems(const Slot& slot, const std::string& path, std::vector<editor::Mark> marks) {
    if (marks.empty()) {
        found_by.erase(path);
        if (problems.erase(path) == 0) return;
    } else {
        found_by[path] = slot.recipe;
        problems.insert_or_assign(path, std::move(marks));
    }
    ++problems_version;
    if (hooks.problems_changed) hooks.problems_changed(path);
}

std::optional<Servers::Impl::Ready> Servers::Impl::ready_for(const std::string& path) const {
    const auto file = files.find(path);
    if (file == files.end() || !file->second.slot || !file->second.slot->client) return std::nullopt;
    Ready out{file->second.slot->client, file->second.slot->client->text_of(path)};
    return out.text && out.client->state() == State::ready ? std::optional(std::move(out)) : std::nullopt;
}

std::map<std::string, text::Text> Servers::Impl::open_texts() const {
    std::map<std::string, text::Text> out;
    for (const auto& [path, file] : files) out.emplace(path, file.text);
    return out;
}

// ── what the window says ────────────────────────────────────────────────────

Servers::Servers(std::string root, Hooks hooks, const std::vector<Recipe>* given)
    : m_impl(std::make_shared<Impl>(std::move(root), std::move(hooks), given ? *given : recipes())) {}

Servers::~Servers() {
    for (auto& [id, slot] : m_impl->slots) slot.cancel.cancel();
}

void Servers::opened(const std::string& path, const syntax::Language& language, const text::Text& text) {
    Impl::Slot* slot = m_impl->slot_for(language);
    Impl::OpenFile& file = m_impl->files.insert_or_assign(path, Impl::OpenFile{&language, text, slot}).first->second;
    if (!slot || !m_impl->enabled || slot->installing) return;
    if (slot->client) m_impl->open(path, file);
    else m_impl->wake(*slot, path);
}

void Servers::changed(const std::string& path, const text::Text& now, const std::vector<text::Change>& changes) {
    const auto file = m_impl->files.find(path);
    if (file == m_impl->files.end()) return;
    file->second.text = now;
    if (file->second.slot && file->second.slot->client) file->second.slot->client->change(path, now, changes);
}

void Servers::saved(const std::string& path) {
    const auto file = m_impl->files.find(path);
    if (file != m_impl->files.end() && file->second.slot && file->second.slot->client) file->second.slot->client->save(path);
}

void Servers::closed(const std::string& path) {
    const auto file = m_impl->files.find(path);
    if (file == m_impl->files.end()) return;
    Impl::Slot* slot = file->second.slot;
    m_impl->files.erase(file);
    if (!slot) return;
    // Without a file for it nobody has to say yes any more.
    if (!slot->asks.empty()) m_impl->hooks.state_changed();
    if (!slot->client) return;
    slot->client->close(path);
    m_impl->drop_when_idle(*slot);
}

void Servers::changed_on_disk(const std::vector<std::string>& paths) {
    for (auto& [id, slot] : m_impl->slots) {
        if (slot.client) slot.client->files_changed(paths);
    }
}

bool Servers::is_open(const std::string& path) const { return m_impl->files.contains(path); }

std::function<void()> Servers::later(std::function<void(Servers&)> act) {
    return [this, here = std::weak_ptr(m_impl), act = std::move(act)] {
        if (!here.expired()) act(*this);
    };
}

void Servers::Impl::restart(Slot& slot) {
    if (slot.installing) return;
    drop(slot);
    if (enabled) wake(slot, file_of(slot));
}

void Servers::restart(const syntax::Language& language) {
    if (Impl::Slot* slot = m_impl->slot_for(language)) m_impl->restart(*slot);
}

void Servers::restart(const std::string& id) {
    if (Impl::Slot* slot = m_impl->slot_by_id(id)) m_impl->restart(*slot);
}

void Servers::Impl::trust(const Slot& slot) {
    if (slot.asks.empty()) return;
    const auto remember = [folder = slot.asks] {
        const auto done = settings::trust(folder);
        return done ? std::string() : done.reason();
    };
    platform::in_background(remember, [weak = weak_from_this()](const std::string& problem) {
        const auto self = weak.lock();
        if (!self) return;
        // The yes holds for every server that waits for this folder.
        for (auto& [id, waiting] : self->slots) {
            if (waiting.asks.empty()) continue;
            waiting.detail = problem;
            self->wake(waiting, self->file_of(waiting));
        }
    });
}

void Servers::trust_project(const syntax::Language& language) {
    if (const Impl::Slot* slot = m_impl->slot_for(language)) m_impl->trust(*slot);
}

void Servers::trust_project(const std::string& id) {
    if (const Impl::Slot* slot = m_impl->slot_by_id(id)) m_impl->trust(*slot);
}

void Servers::set_enabled(bool enabled) {
    if (std::exchange(m_impl->enabled, enabled) == enabled) return;
    for (auto& [id, slot] : m_impl->slots) m_impl->drop(slot);
    if (enabled) {
        for (const auto& [path, file] : m_impl->files) {
            if (file.slot && !file.slot->installing) m_impl->wake(*file.slot, path);
        }
    }
    m_impl->hooks.state_changed();
}

const std::map<std::string, std::vector<editor::Mark>>& Servers::problems() const { return m_impl->problems; }
std::uint64_t Servers::problems_version() const { return m_impl->problems_version; }

} // namespace guoi::lsp
