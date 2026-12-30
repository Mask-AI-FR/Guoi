// The projects one server works for: often one, more when the folder that is open
// holds several.
#include "lsp/client.hpp"

#include "lsp/uri.hpp"

#include <algorithm>
#include <filesystem>
#include <utility>

namespace guoi::lsp {

namespace {

using json::Value;

Value as_folder(const std::string& folder) { return Value::object({{"uri", uri_of(folder)}, {"name", std::filesystem::path(folder).filename().string()}}); }

} // namespace

void Client::add_folder(const std::string& folder, json::Value settings) {
    if (std::any_of(m_projects.begin(), m_projects.end(), [&folder](const Project& project) { return project.folder == folder; })) return;
    m_projects.push_back({folder, std::move(settings)});
    if (m_state == State::ready) tell_new_folders(); // else as soon as it is
}

void Client::tell_new_folders() {
    const std::size_t known = std::exchange(m_known_projects, m_projects.size());
    // One that cannot take in more still gets the files in them.
    if (known == m_projects.size() || !m_abilities.more_folders) return;
    Value added(json::Array{});
    for (std::size_t i = known; i < m_projects.size(); ++i) added.push(as_folder(m_projects[i].folder));
    m_conversation->tell("workspace/didChangeWorkspaceFolders", Value::object({{"event", Value::object({{"added", added}, {"removed", Value(json::Array{})}})}}));
}

json::Value Client::folders() const {
    if (m_projects.empty()) return {}; // no project at all, which is not the same as none of them
    Value out(json::Array{});
    for (const Project& project : m_projects) out.push(as_folder(project.folder));
    return out;
}

const Client::Project* Client::project_of(const std::string& path) const {
    // Closed: such a path can lead out of the folder that its beginning names.
    if ((path + "/").find("/../") != std::string::npos) return nullptr;
    const Project* nearest = nullptr;
    for (const Project& project : m_projects) {
        if (path != project.folder && !path.starts_with(project.folder + "/")) continue;
        if (!nearest || project.folder.size() > nearest->folder.size()) nearest = &project;
    }
    return nearest;
}

} // namespace guoi::lsp
