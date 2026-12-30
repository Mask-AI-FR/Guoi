// A folder of its own for one test, and names of the environment that point
// into it. Both are as before when the test ends.
#pragma once

#include <unistd.h>

#include <atomic>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>

namespace guoi::test {

class OwnFolder {
public:
    OwnFolder() : m_path(std::filesystem::temp_directory_path() / name()) { std::filesystem::create_directories(m_path); }
    ~OwnFolder() {
        std::error_code error; // a leftover in /tmp does no harm
        std::filesystem::remove_all(m_path, error);
    }
    OwnFolder(const OwnFolder&) = delete;
    OwnFolder& operator=(const OwnFolder&) = delete;
    [[nodiscard]] const std::filesystem::path& path() const { return m_path; }

private:
    static std::string name() {
        static std::atomic<int> count = 0;
        return "guoi-own-" + std::to_string(::getpid()) + "-" + std::to_string(++count);
    }
    std::filesystem::path m_path;
};

class Variable {
public:
    Variable(const char* name, const std::string& value) : m_name(name) {
        if (const char* old = std::getenv(name)) m_old = old;
        ::setenv(name, value.c_str(), 1);
    }
    ~Variable() {
        if (m_old) ::setenv(m_name, m_old->c_str(), 1);
        else ::unsetenv(m_name);
    }
    Variable(const Variable&) = delete;
    Variable& operator=(const Variable&) = delete;

private:
    const char* m_name;
    std::optional<std::string> m_old;
};

} // namespace guoi::test
