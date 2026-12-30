// Which servers there are, and bringing or removing one.
#include "lsp/farewell.hpp"
#include "lsp/installer.hpp"
#include "lsp/servers_state.hpp"
#include "platform/tasks.hpp"
#include "settings/trust.hpp"

#include <algorithm>
#include <chrono>
#include <map>

namespace guoi::lsp {

namespace {

constexpr std::chrono::seconds kLookAgain(10);

} // namespace

Info Servers::Impl::describe(const Slot& slot) const {
    const Recipe& recipe = *slot.recipe;
    Info out;
    out.id = recipe.id;
    out.server = recipe.name;
    out.detail = slot.detail;
    out.elsewhere = recipe.elsewhere;
    out.note = recipe.note;
    out.runs = recipe.runs;
    out.needs = slot.lacks;
    out.version = recipe.version;
    for (const std::string& id : recipe.languages) {
        const syntax::Language& language = syntax::language_by_id(id);
        if (language.id == id) out.languages.push_back(language.name); // others are not known to this Guoi yet
    }
    if (!recipe.downloads.empty()) out.install = recipe.name + " " + recipe.version + " from " + recipe.from + ", " + shown_size(recipe.download_size());
    else if (!recipe.build.empty()) out.install = recipe.name + " " + recipe.version + " from " + recipe.from + ", built on this computer";
    out.found = slot.launch.has_value();
    out.ours = slot.launch && !slot.launch->home.empty();
    out.state = state_of(slot);
    if (slot.client && !slot.installing) {
        const std::optional<Client::Work> work = slot.client->long_work();
        out.detail = slot.client->detail();
        out.busy = work.has_value();
        out.percent = work ? work->percent : -1;
        out.trouble = slot.client->complaint();
    }
    out.formats = slot.client && slot.client->abilities().format;
    return out;
}

State Servers::Impl::state_of(const Slot& slot) const {
    if (slot.installing) return State::installing;
    if (!enabled) return State::off;
    if (slot.client) return slot.client->state();
    if (!slot.looked) return State::starting; // nobody knows yet, and it will not take long
    if (!slot.launch) return State::missing;
    // Nobody has to say yes to a server that has nothing to do here.
    return slot.asks.empty() || file_of(slot).empty() ? State::ready : State::asks;
}

std::vector<Servers::Impl::Slot*> Servers::Impl::together_with(const Slot& slot) {
    std::vector<Slot*> out;
    for (auto& [id, other] : slots) {
        if (other.recipe->home == slot.recipe->home) out.push_back(&other);
    }
    return out;
}

std::string Servers::Impl::file_of(const Slot& slot) const {
    const auto file = std::find_if(files.begin(), files.end(), [&slot](const auto& entry) { return entry.second.slot == &slot; });
    return file == files.end() ? std::string() : file->first;
}

void Servers::Impl::install(Slot& slot) {
    if (slot.installing || !slot.recipe->can_install()) return;
    const platform::Cancel cancel;
    for (Slot* one : together_with(slot)) {
        drop(*one);
        one->installing = true;
        one->detail = "Starting";
        one->cancel = cancel;
    }
    const auto weak = weak_from_this();
    const std::string id = slot.recipe->id;
    const auto step = [weak, id](const std::string& what) {
        platform::on_window([weak, id, what] {
            const auto self = weak.lock();
            if (!self || !self->slots.at(id).installing || self->slots.at(id).detail == what) return;
            for (Slot* one : self->together_with(self->slots.at(id))) one->detail = what;
            self->hooks.state_changed();
        });
    };
    on_its_own([weak, id, step, recipe = *slot.recipe, cancel] {
        const auto done = lsp::install(recipe, home_of(recipe), cancel, step);
        platform::on_window([weak, id, problem = done ? std::string() : done.reason()] {
            if (const auto self = weak.lock()) self->installed(self->slots.at(id), problem);
        });
    });
    hooks.state_changed();
}

void Servers::Impl::installed(Slot& slot, const std::string& problem) {
    for (Slot* one : together_with(slot)) {
        one->installing = false;
        one->looked = false;
        one->detail = problem;
        wake(*one, file_of(*one));
    }
    hooks.state_changed();
}

void Servers::Impl::remove(Slot& slot) {
    if (slot.installing) return slot.cancel.cancel();
    for (Slot* one : together_with(slot)) drop(*one);
    const auto away = [recipe = *slot.recipe] {
        const auto done = uninstall(recipe, home_of(recipe));
        return done ? std::string() : done.reason();
    };
    platform::in_background(away, [weak = weak_from_this(), id = slot.recipe->id](const std::string& problem) {
        if (const auto self = weak.lock()) self->installed(self->slots.at(id), problem);
    });
}

Info Servers::info(const syntax::Language& language) const {
    Impl::Slot* slot = m_impl->slot_for(language);
    if (!slot) return {};
    // Git asks about the same folders, and nobody should have to say yes twice.
    if (!slot->asks.empty() && slot->yes_count != settings::yes_count()) m_impl->wake(*slot, m_impl->file_of(*slot));
    return m_impl->describe(*slot);
}

std::vector<Info> Servers::all() const {
    std::vector<Info> out;
    std::map<std::string, std::size_t> places; // servers that come together are one line
    for (const Recipe& recipe : m_impl->recipes) {
        Impl::Slot& slot = m_impl->slots.at(recipe.id);
        // Somebody may bring a missing one with their system's package manager.
        const bool old_news = !slot.looked || std::chrono::steady_clock::now() - slot.looked_at > kLookAgain;
        if (old_news && !slot.installing && !slot.client) m_impl->wake(slot, m_impl->file_of(slot));
        Info info = m_impl->describe(slot);
        const auto [place, added] = places.emplace(recipe.home, out.size());
        if (added) {
            out.push_back(std::move(info));
            continue;
        }
        Info& first = out[place->second];
        first.languages.insert(first.languages.end(), info.languages.begin(), info.languages.end());
        if (first.state == State::ready || first.state == State::starting) first.state = info.state;
    }
    return out;
}

void Servers::install(const syntax::Language& language) {
    if (Impl::Slot* slot = m_impl->slot_for(language)) m_impl->install(*slot);
}

void Servers::install(const std::string& id) {
    if (Impl::Slot* slot = m_impl->slot_by_id(id)) m_impl->install(*slot);
}

void Servers::remove(const std::string& id) {
    if (Impl::Slot* slot = m_impl->slot_by_id(id)) m_impl->remove(*slot);
}

} // namespace guoi::lsp
