// The list of errors and warnings of the project.
#pragma once

#include "lsp/servers.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <memory>
#include <string>

namespace guoi::lsp {

class ProblemsView {
public:
    // `servers` must live longer. `open` shows a place in the code.
    ProblemsView(Servers& servers, std::string root, std::function<void(const Place&)> open);
    ~ProblemsView();
    ProblemsView(const ProblemsView&) = delete;
    ProblemsView& operator=(const ProblemsView&) = delete;

    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui);
    [[nodiscard]] int count() const; // errors and warnings
    // The language of the file in front, or nothing: when nobody looks for
    // problems in it, the view says so.
    void show_language(const syntax::Language* language);

private:
    struct State;
    std::shared_ptr<State> m_state;
};

} // namespace guoi::lsp
