// An open file with help from the "clever" fake server, on a test stage.
#pragma once

#include "editor/view.hpp"
#include "look/widgets.hpp"
#include "lsp/fake_server.hpp"
#include "lsp/help.hpp"
#include "lsp/own_folder.hpp"
#include "lsp/recipe.hpp"
#include "platform/tasks.hpp"
#include "support/stage.hpp"

#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace guoi::test {

// Servers are real programs, so waiting for them takes real time too.
inline bool until(Stage& stage, const std::function<bool()>& reached) {
    for (int i = 0; i < 2500; ++i) {
        if (platform::run_window_tasks() > 0) stage.draw();
        stage.wait(0.02f);
        if (reached()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
}

class HelpDesk {
public:
    OwnFolder own;
    Variable data{"XDG_DATA_HOME", (own.path() / "data").string()};
    FakeServer fake;
    std::vector<lsp::Recipe> recipes;
    const syntax::Language& language = syntax::language_by_id("python");
    std::string file = (own.path() / "shop.py").string();
    editor::Document document;
    std::vector<lsp::Place> opened;
    std::string title;
    std::vector<lsp::Place> choice;
    std::vector<lsp::FileEdit> applied;
    bool can_apply = true;

private:
    std::unique_ptr<syntax::Syntax> m_syntax;
    std::unique_ptr<editor::View> m_view;
    std::unique_ptr<Stage> m_stage;
    std::unique_ptr<lsp::Servers> m_servers;
    std::unique_ptr<lsp::Help> m_help;

public:
    explicit HelpDesk(const std::string& text, const std::string& mode = "clever") : document(text::Text(text)) {
        look::close_overlays();
        m_syntax = std::make_unique<syntax::Syntax>(language, [] { platform::repaint(); });
        m_syntax->reset(document.text());
        m_view = std::make_unique<editor::View>("code", document, *m_syntax);
        m_stage = std::make_unique<Stage>([this](bamboo::Ui& ui) {
            bamboo::Element out = bamboo::div().size_full().flex_col().bg(look::tokens().slab);
            return out.child(m_view->build(ui)).child(look::overlays(ui));
        });
        lsp::Recipe recipe;
        recipe.id = recipe.home = "clever";
        recipe.name = "Clever";
        recipe.languages = {language.id};
        recipe.program = mode.empty() ? std::vector<std::string>{"no-such-server"} : fake.words(mode);
        recipe.elsewhere = "It comes with nothing.";
        recipes.push_back(recipe);
        m_servers = std::make_unique<lsp::Servers>(own.path().string(), lsp::Servers::Hooks{[this](const std::string&) { show_problems(); }, [] { platform::repaint(); }, {}}, &recipes);
        lsp::Help::Hooks hooks;
        hooks.open = [this](const lsp::Place& place) { opened.push_back(place); };
        hooks.choose = [this](const std::string& words, const std::vector<lsp::Place>& places) { title = words, choice = places; };
        hooks.apply = [this](const std::vector<lsp::FileEdit>& edits) { return applied = edits, can_apply; };
        m_help = std::make_unique<lsp::Help>(*m_view, document, *m_servers, language, file, std::move(hooks));
        connect();
        m_servers->opened(file, language, document.text());
        m_view->focus();
        m_stage->draw();
    }
    ~HelpDesk() {
        m_help.reset();
        m_servers.reset();
        m_stage.reset();
        platform::settle();
    }

    [[nodiscard]] Stage& stage() { return *m_stage; }
    [[nodiscard]] editor::View& view() { return *m_view; }
    [[nodiscard]] lsp::Help& help() { return *m_help; }
    [[nodiscard]] lsp::Servers& servers() { return *m_servers; }

    bool until(const std::function<bool()>& reached) { return test::until(*m_stage, reached); }
    bool ready() {
        return until([this] { return m_servers->info(language).state == lsp::State::ready; });
    }
    bool sees(const std::string& words) {
        return until([&] { return m_stage->shows(words); });
    }
    void run(const std::string& id) {
        const std::vector<keys::Command> all = m_help->commands();
        const auto found = std::find_if(all.begin(), all.end(), [&id](const keys::Command& one) { return one.id == id; });
        if (found != all.end()) found->run();
        m_stage->draw();
    }

private:
    void connect() {
        document.listen([this](const text::Text& now, const std::vector<text::Change>& changes) {
            m_syntax->changed(now, changes);
            m_servers->changed(file, now, changes);
        });
        m_view->before_key = [this](int key, int mods) { return m_help->before_key(key, mods); };
        m_view->on_typed = [this](std::string_view typed) { m_help->on_typed(typed); };
        m_view->on_moved = [this] { m_help->on_moved(); };
        m_view->on_rest = [this](text::Position at) { m_help->on_rest(at); };
        m_view->on_leave = [this] { m_help->on_leave(); };
        m_view->on_follow = [this](text::Position at) { m_help->on_follow(at); };
    }
    void show_problems() {
        const auto found = m_servers->problems().find(file);
        m_view->set_marks(found == m_servers->problems().end() ? std::vector<editor::Mark>() : found->second);
    }
};

} // namespace guoi::test
