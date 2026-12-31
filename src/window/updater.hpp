// Checks GitHub for a newer version of Guoi, tracks update progress, and
// triggers a clean restart once the new version is installed.
#pragma once

#include "platform/tasks.hpp"
#include "window/lifetime.hpp"
#include "window/release_info.hpp"
#include "window/update_install.hpp"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace guoi::window {

class Updater {
public:
    enum class State { idle, checking, available, working, in_terminal, ready };

    struct Hooks {
        std::function<void()> changed;
        std::function<void(const std::string& command)> run_in_terminal;
        std::function<void()> restart;
        // Overridable in tests so unit tests never touch the network or system packages.
        std::function<ReleaseCheck()> fetch;
        std::function<InstallKind()> detect;
        std::function<InstallOutcome(const InstallRequest&, const platform::Cancel&, const std::function<void(const std::string&)>&)> install;
        std::function<void(const std::string& url)> open_url;
        std::string current_version = GUOI_VERSION;
    };

    explicit Updater(Hooks hooks);
    ~Updater();
    Updater(const Updater&) = delete;
    Updater& operator=(const Updater&) = delete;

    // Replaces whichever hooks are non-empty (used by tests to avoid network/system calls).
    void override_hooks(Hooks overrides);

    // `quiet`: true for automatic startup checks (silent when up to date or offline).
    void check(bool quiet = false);
    // Main button action: installs when available, cancels while downloading, restarts when ready.
    void act();
    void cancel();
    // Called when the "Update" terminal tab exits after a terminal-assisted package install.
    void terminal_ended(int code);

    [[nodiscard]] State state() const { return m_state; }
    [[nodiscard]] const std::optional<ReleaseInfo>& available() const { return m_release; }
    [[nodiscard]] const std::string& status_line() const { return m_status; }
    [[nodiscard]] std::string button_words() const;
    [[nodiscard]] std::string button_tip() const;
    [[nodiscard]] const std::string& current_version() const { return m_current; }
    [[nodiscard]] const std::filesystem::path& executable() const { return m_exe; }

private:
    void checked(bool quiet, ReleaseCheck answer, InstallKind kind);
    void start_install();
    void finished_install(InstallOutcome outcome);
    void cleanup_staging();
    void ask_open_page();
    void notify();

    Hooks m_hooks;
    std::string m_current;
    std::filesystem::path m_exe;
    State m_state = State::idle;
    InstallKind m_kind = InstallKind::manual;
    std::optional<ReleaseInfo> m_release;
    std::string m_status;
    std::string m_step;
    std::filesystem::path m_terminal_staging;
    platform::Cancel m_cancel;
    Lifetime m_lifetime;
};

} // namespace guoi::window
