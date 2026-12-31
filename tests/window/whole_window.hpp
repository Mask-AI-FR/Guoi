// The whole window without a screen, with a home folder and a project of its own.
#pragma once

#include "keys/keys.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "settings/settings.hpp"
#include "support/seen.hpp"
#include "support/stage.hpp"
#include "temporary_folder.hpp"
#include "window/main_window.hpp"

#include <stdlib.h>

#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace guoi::test {

// What Guoi writes by itself goes here, never into the real home folder.
class OwnHome {
public:
    OwnHome() {
        for (const auto& [name, folder] : kFolders) ::setenv(name, (m_folder.path() + folder).c_str(), 1);
        ::setenv("SHELL", "/bin/sh", 1); // one that asks nothing in an empty home
        settings::load();
        settings::remembered() = {};
    }
    [[nodiscard]] const std::string& path() const { return m_folder.path(); }

private:
    static constexpr std::pair<const char*, const char*> kFolders[] = {
        {"HOME", ""}, {"XDG_CONFIG_HOME", "/config"}, {"XDG_STATE_HOME", "/state"}, {"XDG_DATA_HOME", "/data"}, {"XDG_CACHE_HOME", "/cache"}};
    TemporaryFolder m_folder;
};

class WholeWindow {
public:
    // Files of the project: name and text.
    using Files = std::vector<std::pair<std::string, std::string>>;
    explicit WholeWindow(const Files& files, int width = 1280, int height = 800) : m_width(width), m_height(height) {
        std::filesystem::create_directories(root());
        for (const auto& [name, text] : files) write(name, text);
        start({root(), {}, {}});
    }
    ~WholeWindow() {
        platform::settle();
        m_window.reset();
        m_stage.reset();
        look::close_overlays();
    }
    WholeWindow(const WholeWindow&) = delete;
    WholeWindow& operator=(const WholeWindow&) = delete;

    [[nodiscard]] bool works() const { return m_stage->works(); }
    [[nodiscard]] Stage& stage() { return *m_stage; }
    [[nodiscard]] window::MainWindow& window() { return *m_window; }

    [[nodiscard]] std::string root() const { return m_home.path() + "/bakery"; }
    std::string write(const std::string& name, std::string_view text) const {
        const std::filesystem::path file = std::filesystem::path(root()) / name;
        std::filesystem::create_directories(file.parent_path());
        std::ofstream(file, std::ios::binary).write(text.data(), static_cast<std::streamsize>(text.size()));
        return file.string();
    }
    [[nodiscard]] std::string read(const std::string& name) const {
        std::ifstream file(std::filesystem::path(root()) / name, std::ios::binary);
        return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    }

    // Lets the helper threads finish and draws what they brought.
    void settle() {
        platform::settle();
        m_stage->draw();
    }
    // For what other programs do, which no helper thread waits for. Only a
    // broken test waits long.
    [[nodiscard]] bool soon(const std::function<bool()>& happened) {
        using Clock = std::chrono::steady_clock;
        const auto end = Clock::now() + std::chrono::seconds(10);
        auto before = Clock::now();
        while (!happened()) {
            if (Clock::now() > end) return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            platform::run_window_tasks();
            // Some news is only told after a pause, and a busy computer may draw longer
            // than 2 ms: the clock of the stage has to go as fast as the real one.
            const auto now = Clock::now();
            const std::chrono::duration<float> passed = now - before;
            before = now;
            m_stage->wait(passed.count());
            m_stage->draw();
        }
        return true;
    }
    void press(int key, int mods = 0) {
        m_stage->press(key, mods);
        settle();
    }
    void type(std::string_view words) {
        m_stage->type(words);
        settle();
    }
    bool click(std::string_view words) {
        const bool found = m_stage->click(words);
        settle();
        return found;
    }
    [[nodiscard]] bool shows(std::string_view words) const { return m_stage->shows(words); }
    // For names that are in a tab as well.
    void click_in_side_bar(std::string_view words) {
        only_click_in_side_bar(words);
        settle();
    }
    // What the click asks for is still on its way.
    void only_click_in_side_bar(std::string_view words) {
        const bamboo::Frame& frame = bamboo::detail::frame();
        for (const SeenText& text : seen_texts(frame)) {
            const bamboo::Rect place = frame.node(text.id).rect;
            if (text.words != words || place.x > 240) continue;
            return m_stage->click(place.x + place.w / 2, place.y + place.h / 2);
        }
    }

    // The window goes and comes back, as after closing and starting Guoi again.
    void start_again() {
        platform::settle();
        m_window.reset();
        m_stage.reset();
        look::close_overlays();
        start({root(), window::read_session(window::session_file(m_home.path() + "/state/guoi", root())), {}});
    }

    // The program ends in the middle of everything; then Guoi starts again.
    void crash() {
        const std::filesystem::path notes = m_home.path() + "/state/guoi/unsaved";
        const std::filesystem::path copy = m_home.path() + "/copy";
        std::filesystem::copy(notes, copy, std::filesystem::copy_options::recursive);
        m_window.reset(); // this tidies up, which a crash does not
        std::filesystem::remove_all(notes);
        std::filesystem::rename(copy, notes);
        start_again();
    }

private:
    void start(window::Beginning beginning) {
        m_stage = std::make_unique<Stage>([this, beginning](bamboo::Ui& ui) {
            if (!m_window) {
                m_window = std::make_unique<window::MainWindow>(ui);
                m_window->begin(beginning);
            }
            return m_window->build();
        }, m_width, m_height);
        if (m_stage->works()) settle();
    }

    OwnHome m_home;
    int m_width;
    int m_height;
    std::unique_ptr<window::MainWindow> m_window;
    std::unique_ptr<Stage> m_stage;
};

} // namespace guoi::test
