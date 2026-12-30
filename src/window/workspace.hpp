// One open folder (or a few single files) with everything that was opened in
// it. Opening another folder makes a new one.
#pragma once

#include "window/closing.hpp"
#include "window/disk_watch.hpp"
#include "window/folder_parts.hpp"
#include "window/invitation.hpp"
#include "window/layout.hpp"
#include "window/lifetime.hpp"
#include "window/open_files.hpp"
#include "window/recovery.hpp"
#include "window/saver.hpp"
#include "window/session_keeper.hpp"
#include "window/trail.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace guoi::window {

class Workspace {
public:
    struct Hooks {
        // Several places to choose from, such as every use of a function.
        std::function<void(const std::string& title, const std::vector<lsp::Place>&)> choose;
        std::function<void(float x, float y)> code_menu;
        std::function<void(int steps)> zoom;
        // Where should this text go? Calls back only when somebody answers.
        std::function<void(TextFile&, std::function<void(const std::string& path)>)> choose_place;
        std::function<void(int code)> ran; // what Run started came to its end
    };
    // `folder` is empty when only single files are open; `start` is then where
    // terminals begin.
    Workspace(std::string folder, const std::string& start, Hooks hooks);
    ~Workspace();
    Workspace(const Workspace&) = delete;
    Workspace& operator=(const Workspace&) = delete;

    [[nodiscard]] const std::string& root() const { return m_parts->root; }
    [[nodiscard]] FolderParts& parts() { return *m_parts; }
    [[nodiscard]] OpenFiles& files() { return *m_files; }
    [[nodiscard]] Saver& saver() { return m_saver; }
    [[nodiscard]] Closing& closing() { return *m_closing; }
    [[nodiscard]] Layout& layout() { return m_layout; }

    // ── Going places ──
    void look_at(const std::string& path); // as a guest
    void open(const std::string& path);    // to work on it, where it was left
    void go_to(const lsp::Place& place);
    void show_changes(const std::string& path); // of one file, since the last commit
    void compare(TextFile& file);               // with what is on disk now
    void keep(int tab); // no longer a guest
    void move_tab(int tab, int place);
    void go_back();
    void go_forward();
    [[nodiscard]] Trail& trail() { return m_trail; }
    // Files that were on screen, the newest first.
    [[nodiscard]] const std::vector<std::string>& lately() const { return m_lately; }

    void show_side(SideView view);
    void show_terminal(bool shown);
    void apply_settings();

    // ── Texts and the disk ──
    void restore(Session session); // the tabs of the last time
    // Texts from a run that ended badly, and the folders they were kept in.
    void bring_back(std::vector<Note> notes, std::vector<std::unique_ptr<NoteFolder>> left_behind);
    void window_came_back();
    void window_went_away();
    // The end: writes down how everything looks.
    void remember();
    [[nodiscard]] const RunChoice& run_choice() const { return m_run; }
    void choose_run(RunChoice choice);

private:
    [[nodiscard]] FolderHooks folder_hooks();
    [[nodiscard]] TextFile::Hooks text_hooks();
    [[nodiscard]] OpenFiles::Hooks file_hooks();
    [[nodiscard]] Saver::Hooks saver_hooks();
    [[nodiscard]] DiskWatch::Hooks disk_hooks();

    [[nodiscard]] Spot here();
    void go_to_spot(const Spot& spot);
    void another_tab();
    void show_problems(const std::string& path);

    void tabs_changed();
    void keep_note(TextFile& file);
    void saved(TextFile& file);
    void changed_on_disk(const std::vector<std::string>& paths);
    [[nodiscard]] std::vector<std::string> typed_texts();
    void save_texts(const std::vector<std::string>& paths, Saver::Then then);
    [[nodiscard]] Session session();
    bool edit_open_file(const lsp::FileEdit& edit);
    bool edit_files(const std::vector<lsp::FileEdit>& edits);

    Hooks m_hooks;
    Layout m_layout;
    Trail m_trail;
    std::vector<std::string> m_lately;
    RunChoice m_run;
    Recovery m_recovery;
    Saver m_saver;
    Invitation m_invitation;
    std::unique_ptr<FolderParts> m_parts;
    std::unique_ptr<OpenFiles> m_files; // goes before the parts: its texts speak to the servers
    std::unique_ptr<Closing> m_closing;
    std::unique_ptr<DiskWatch> m_disk;
    std::unique_ptr<SessionKeeper> m_session; // only with a folder
    Lifetime m_lifetime;
};

} // namespace guoi::window
