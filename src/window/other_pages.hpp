// A tab that is no file: what changed in one.
#pragma once

#include "git/diff_view.hpp"
#include "settings/settings.hpp"
#include "window/page.hpp"

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace guoi::window {

// What changed in a file since the last commit, or between two texts of it.
class DifferencePage final : public Page {
public:
    explicit DifferencePage(std::unique_ptr<git::DiffView> view) : m_view(std::move(view)) { apply_settings(); }
    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui) override { return m_view->build(ui); }
    void focus() override { m_view->focus(); }
    void apply_settings() override { m_view->set_font_size(settings::current().code_size); }
    [[nodiscard]] std::vector<keys::Command> commands() override { return m_view->commands(); }
    void changed_on_disk(const std::vector<std::string>&) override { m_view->refresh(); }

private:
    std::unique_ptr<git::DiffView> m_view;
};

} // namespace guoi::window
