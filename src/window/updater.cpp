#include "window/updater.hpp"

#include "look/widgets.hpp"
#include "platform/process.hpp"

#include <system_error>
#include <utility>

namespace guoi::window {

namespace {

void open_in_browser(const std::string& url) {
    platform::in_background([url] { static_cast<void>(platform::start_alone({{"xdg-open", url}})); });
}

} // namespace

Updater::Updater(Hooks hooks)
    : m_hooks(std::move(hooks)),
      m_current(m_hooks.current_version.empty() ? std::string(GUOI_VERSION) : m_hooks.current_version),
      m_exe(own_executable()) {
    if (!m_hooks.fetch) m_hooks.fetch = [ver = m_current] { return fetch_latest_release(ver); };
    if (!m_hooks.detect) m_hooks.detect = [exe = m_exe] { return detect_install(exe); };
    if (!m_hooks.install) m_hooks.install = download_and_install;
    if (!m_hooks.open_url) m_hooks.open_url = open_in_browser;
}

Updater::~Updater() {
    m_cancel.cancel();
    cleanup_staging();
}

void Updater::override_hooks(Hooks overrides) {
    if (overrides.changed) m_hooks.changed = std::move(overrides.changed);
    if (overrides.run_in_terminal) m_hooks.run_in_terminal = std::move(overrides.run_in_terminal);
    if (overrides.restart) m_hooks.restart = std::move(overrides.restart);
    if (overrides.fetch) m_hooks.fetch = std::move(overrides.fetch);
    if (overrides.detect) m_hooks.detect = std::move(overrides.detect);
    if (overrides.install) m_hooks.install = std::move(overrides.install);
    if (overrides.open_url) m_hooks.open_url = std::move(overrides.open_url);
    if (!overrides.current_version.empty()) m_current = std::move(overrides.current_version);
}

void Updater::notify() {
    if (m_hooks.changed) m_hooks.changed();
}

void Updater::cleanup_staging() {
    if (m_terminal_staging.empty()) return;
    std::error_code ignored;
    std::filesystem::remove_all(m_terminal_staging, ignored);
    m_terminal_staging.clear();
}

void Updater::check(bool quiet) {
    if (m_state == State::checking || m_state == State::working || m_state == State::in_terminal || m_state == State::ready) return;
    m_state = State::checking;
    m_status = "Checking GitHub for new versions";
    notify();
    platform::in_background(
        [fetch = m_hooks.fetch, detect = m_hooks.detect] {
            return std::pair(fetch(), detect());
        },
        m_lifetime.guard([this, quiet](std::pair<ReleaseCheck, InstallKind> result) {
            checked(quiet, std::move(result.first), result.second);
        }));
}

void Updater::checked(bool quiet, ReleaseCheck answer, InstallKind kind) {
    if (!answer.release) {
        m_state = m_release ? State::available : State::idle;
        m_status = quiet ? std::string() : answer.error;
        if (!quiet && !answer.error.empty()) look::say(answer.error, true);
        return notify();
    }
    const std::optional<Version> now = parse_version(m_current);
    if (!now || answer.release->version <= *now) {
        m_release.reset();
        m_state = State::idle;
        m_status = "Guoi " + m_current + " is up to date";
        if (!quiet) look::say(m_status);
        return notify();
    }
    m_release = std::move(answer.release);
    m_kind = kind;
    m_state = State::available;
    m_status = "Guoi " + written(m_release->version) + " is available";
    notify();
}

void Updater::act() {
    if (m_state == State::ready) {
        if (m_hooks.restart) m_hooks.restart();
        return;
    }
    if (m_state == State::working) return cancel();
    if (m_state == State::idle) return check(false);
    if (m_state != State::available || !m_release) return;
    if (m_kind == InstallKind::manual || !m_release->asset_for(m_kind) || !m_release->sha256sums) return ask_open_page();
    start_install();
}

void Updater::cancel() {
    if (m_state != State::working) return;
    m_cancel.cancel();
    m_step = "Stopping";
    notify();
}

void Updater::ask_open_page() {
    const std::string ver = written(m_release->version);
    const std::string url = m_release->page_url;
    look::Question question;
    question.title = "Guoi " + ver + " is available";
    question.body = "This copy of Guoi cannot replace itself automatically. Download the new version from GitHub to update.";
    question.answers = {{.words = "Open download page", .main = true, .click = [open = m_hooks.open_url, url] { open(url); }}, {.words = "Cancel"}};
    look::ask(std::move(question));
}

void Updater::start_install() {
    m_state = State::working;
    m_step = "Downloading";
    m_status = "Updating to Guoi " + written(m_release->version);
    m_cancel = platform::Cancel();
    notify();
    const InstallRequest request{*m_release, m_kind, m_exe};
    const std::function<void(std::string)> report = m_lifetime.guard([this](std::string words) {
        if (m_state != State::working) return;
        m_step = std::move(words);
        m_status = m_step;
        notify();
    });
    platform::in_background(
        [install = m_hooks.install, request, cancel = m_cancel, report] {
            return install(request, cancel, [report](const std::string& words) {
                platform::on_window([report, words] { report(words); });
            });
        },
        m_lifetime.guard([this](InstallOutcome outcome) { finished_install(std::move(outcome)); }));
}

void Updater::finished_install(InstallOutcome outcome) {
    if (outcome.status == InstallOutcome::Status::done) {
        m_state = State::ready;
        m_step.clear();
        const std::string ver = m_release ? written(m_release->version) : std::string();
        m_status = "Guoi " + ver + " is ready. Restart to use it.";
        look::say_with_action("Guoi " + ver + " is installed", false, "Restart", m_lifetime.guard([this] {
            if (m_hooks.restart) m_hooks.restart();
        }));
        return notify();
    }
    if (outcome.status == InstallOutcome::Status::needs_terminal && m_hooks.run_in_terminal) {
        m_state = State::in_terminal;
        m_step = "Installing in terminal";
        m_status = "Finish the update in the terminal";
        m_terminal_staging = std::move(outcome.staging);
        m_hooks.run_in_terminal(outcome.detail);
        return notify();
    }
    m_state = State::available;
    m_step.clear();
    m_status = m_release ? "Guoi " + written(m_release->version) + " is available" : std::string();
    if (outcome.status == InstallOutcome::Status::failed && !outcome.detail.empty()) look::say(outcome.detail, true);
    notify();
}

void Updater::terminal_ended(int code) {
    if (m_state != State::in_terminal) return;
    cleanup_staging();
    if (code == 0) {
        m_state = State::ready;
        m_step.clear();
        const std::string ver = m_release ? written(m_release->version) : std::string();
        m_status = "Guoi " + ver + " is ready. Restart to use it.";
        look::say_with_action("Guoi " + ver + " is installed", false, "Restart", m_lifetime.guard([this] {
            if (m_hooks.restart) m_hooks.restart();
        }));
    } else {
        m_state = State::available;
        m_step.clear();
        m_status = m_release ? "Guoi " + written(m_release->version) + " is available" : std::string();
        look::say("The update did not finish. Check the terminal and try again.", true);
    }
    notify();
}

std::string Updater::button_words() const {
    switch (m_state) {
    case State::available: return m_release ? "Update to " + written(m_release->version) : "Update";
    case State::working:
    case State::in_terminal: return m_step.empty() ? "Updating" : m_step;
    case State::ready: return "Restart to update";
    case State::idle:
    case State::checking: return {};
    }
    return {};
}

std::string Updater::button_tip() const {
    switch (m_state) {
    case State::available: return m_release ? "Download and install Guoi " + written(m_release->version) : "Update Guoi";
    case State::working: return "Click to cancel the download";
    case State::in_terminal: return "Installing in the terminal below";
    case State::ready: return "Close and reopen Guoi to use the new version";
    case State::idle:
    case State::checking: return {};
    }
    return {};
}

} // namespace guoi::window
