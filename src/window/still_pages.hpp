// Pages that only say something: a file that is still being read, and one that
// is no text.
#pragma once

#include "window/page.hpp"

#include <cstdint>
#include <string>

namespace guoi::window {

class WaitingPage final : public Page {
public:
    explicit WaitingPage(std::string name) : m_name(std::move(name)) {}
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui) override;

private:
    std::string m_name;
};

class OtherPage final : public Page {
public:
    OtherPage(std::string path, std::string kind, std::uintmax_t size) : m_path(std::move(path)), m_kind(std::move(kind)), m_size(size) {}
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui) override;

private:
    std::string m_path;
    std::string m_kind;
    std::uintmax_t m_size;
};

} // namespace guoi::window
