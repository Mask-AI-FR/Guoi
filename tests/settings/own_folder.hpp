// Every test here gets settings, state and data folders of its own, never the user's.
#pragma once

#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "settings/settings.hpp"

#include <doctest/doctest.h>

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <unistd.h>

namespace guoi::test {

class OwnFolder {
public:
    OwnFolder() {
        static std::atomic<int> count = 0;
        m_path = std::filesystem::temp_directory_path() / ("guoi-settings-" + std::to_string(::getpid()) + "-" + std::to_string(++count));
        std::filesystem::create_directories(m_path);
        ::setenv("XDG_CONFIG_HOME", (m_path / "config").c_str(), 1);
        ::setenv("XDG_STATE_HOME", (m_path / "state").c_str(), 1);
        ::setenv("XDG_DATA_HOME", (m_path / "data").c_str(), 1);
        // The desktop of this computer must not decide how a test ends.
        ::setenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nowhere", 1);
        settings::load();
    }
    ~OwnFolder() {
        settings::finish();
        platform::settle();
        std::filesystem::remove_all(m_path);
    }
    OwnFolder(const OwnFolder&) = delete;
    OwnFolder& operator=(const OwnFolder&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const { return m_path; }
    void write(const std::string& text) const { put(settings::file_path(), text); }
    [[nodiscard]] std::string text() const {
        settings::finish();
        return get(settings::file_path());
    }
    [[nodiscard]] std::string state_file() const { return (m_path / "state/guoi/remembered.json").string(); }

    static void put(const std::string& path, const std::string& text) {
        std::filesystem::create_directories(std::filesystem::path(path).parent_path());
        std::ofstream(path, std::ios::binary) << text;
    }
    static std::string get(const std::string& path) {
        std::ostringstream out;
        out << std::ifstream(path, std::ios::binary).rdbuf();
        return out.str();
    }

private:
    std::filesystem::path m_path;
};

} // namespace guoi::test
