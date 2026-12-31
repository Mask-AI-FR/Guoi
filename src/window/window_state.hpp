// What lives as long as the window: the open folder and what floats over it.
#pragma once

#include "window/palette.hpp"
#include "window/place_dialog.hpp"
#include "window/runner.hpp"
#include "window/session.hpp"
#include "window/shown_keys.hpp"
#include "window/updater.hpp"
#include "window/workspace.hpp"

#include <bamboo/core/app.hpp>

#include <memory>
#include <string>
#include <vector>

namespace guoi::window {

struct WindowState {
    explicit WindowState(bamboo::Ui& ui);
    WindowState(const WindowState&) = delete;
    WindowState& operator=(const WindowState&) = delete;

    bamboo::Ui& ui;
    std::unique_ptr<Workspace> workspace; // there from the first build on
    Palette palette;
    PlaceDialog place_dialog;
    Runner runner;
    Updater updater;
    ShownKeys keys;      // as of the last drawing
    bool may_go = false; // every question about unsaved texts is answered
    Lifetime lifetime;   // goes first
};

// ── Opening ──
// Another folder in this window, or none ("" = only single files). Asks about
// unsaved texts first.
void open_folder(WindowState& state, const std::string& folder);
// The first folder of the window, with how it looked the last time.
void start_with(WindowState& state, const std::string& folder, Session session);
// A folder or a file, wherever the path came from.
void open_path(WindowState& state, const std::string& path);
void open_dragged(WindowState& state, const std::string& path); // from the tree
void ask_what_to_open(WindowState& state); // Ctrl+O
void open_another_window(WindowState& state);
void open_settings(WindowState& state);
// Asks about unsaved work, saves the session, starts the updated binary and closes this window.
void restart_window(WindowState& state);

// ── Going away ──
// False: a question has to be answered first; the window closes after that.
[[nodiscard]] bool may_close(WindowState& state);
// Texts from a run that ended badly are offered again.
void offer_unsaved_texts(WindowState& state);

} // namespace guoi::window
