// What can be done with a file: the menu, the trash, other programs.
#include "look/widgets.hpp"
#include "platform/files.hpp"
#include "platform/process.hpp"
#include "platform/tasks.hpp"
#include "project/files_state.hpp"
#include "project/listing.hpp"

#include <array>
#include <cctype>
#include <functional>
#include <string_view>
#include <utility>

namespace guoi::project {

namespace {

// "file:///home/me/a%20b": how programs tell each other about files.
std::string address_of(const std::string& path) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    std::string out = "file://";
    for (const char c : path) {
        const auto byte = static_cast<unsigned char>(c);
        if (std::isalnum(byte) || std::string_view("/-_.~").find(c) != std::string_view::npos) {
            out += c;
        } else {
            out += '%';
            out += kDigits[byte >> 4];
            out += kDigits[byte & 15];
        }
    }
    return out;
}

// Asks the file manager to mark the file. Not every one can, so opening its
// folder is the second try.
bool show_outside(const std::string& path, bool folder) {
    if (!folder) {
        const std::array<std::string, 3> where = {"--dest=org.freedesktop.FileManager1", "/org/freedesktop/FileManager1",
                                                  "org.freedesktop.FileManager1.ShowItems"};
        const platform::Finished shown = platform::run({{"dbus-send", "--session", "--type=method_call", "--print-reply", where[0],
                                                         where[1], where[2], "array:string:" + address_of(path), "string:"},
                                                        "/", {}, {}}, 10);
        if (shown.started && shown.code == 0) return true;
    }
    const platform::Finished opened = platform::run({{"xdg-open", folder ? path : parent_of(path)}, "/", {}, {}}, 10);
    return opened.started && (opened.code == 0 || opened.timed_out);
}

} // namespace

void FilesView::State::open_menu(const std::string& path, float x, float y) {
    // A name that is being typed is taken now, as by a click. And a right click on
    // the free space ends the typing in any field: nobody would have the keyboard
    // when the menu closes.
    const bool nobody = ui->focused_edit_key().empty() && ui->focused_surface_key().empty();
    if (nobody || at_the_field()) take_keyboard();
    const bool top = path == index.root();
    const auto place = tree.place_of(path);
    const bool folder = top || (place && tree.rows()[*place].entry->folder);
    const std::string inside = folder ? path : parent_of(path);
    // The menu can still be up when another folder is opened, and this view gone.
    const auto then = [weak = weak_from_this()](std::function<void(State&)> run) {
        return [weak, run = std::move(run)] {
            if (const auto state = weak.lock()) run(*state);
        };
    };
    std::vector<look::MenuItem> items;
    items.push_back({"New file", "", "FileAdd", true, false, then([inside](State& now) { now.name_new(Naming::What::file, inside); })});
    items.push_back({"New folder", "", "FolderAdd", true, false, then([inside](State& now) { now.name_new(Naming::What::folder, inside); })});
    items.push_back({});
    if (!top) items.push_back({"Rename", "F2", "Pencil", true, false, then([path](State& now) { now.name_again(path); })});
    items.push_back({"Copy path", "", "Copy", true, false, then([path](State& now) { now.ui->set_clipboard_text(path); })});
    if (hooks.open_terminal) {
        items.push_back({"Open a terminal here", "", "Terminal", true, false, then([inside](State& now) { now.hooks.open_terminal(inside); })});
    }
    items.push_back({"Show in the file manager", "", "Open", true, false, then([path](State& now) { now.show_in_file_manager(path); })});
    if (!top) {
        items.push_back({});
        items.push_back({"Move to the trash", "Del", "Delete", true, true, then([path](State& now) { now.ask_to_delete(path); })});
    }
    look::open_menu(x, y, std::move(items));
}

void FilesView::State::show_in_file_manager(const std::string& path) {
    platform::in_background([path, folder = path == index.root()] { return show_outside(path, folder); },
                            [](bool worked) {
                                if (!worked) look::say("No file manager was found on this computer", true);
                            });
}

void FilesView::State::ask_to_delete(const std::string& path) {
    const auto place = tree.place_of(path);
    if (!place) return;
    const bool folder = tree.rows()[*place].entry->folder;
    look::Question question;
    question.title = "Move " + name_of(path) + " to the trash?";
    question.body = folder ? "The folder goes there with everything in it. You can take it back from the trash." : "You can take it back from the trash.";
    look::Button yes, no;
    yes.words = "Move to the trash";
    yes.main = true;
    yes.risky = true;
    yes.click = [weak = weak_from_this(), path] {
        if (const auto state = weak.lock()) state->delete_now(path);
    };
    no.words = "Cancel";
    no.click = [weak = weak_from_this()] {
        if (const auto state = weak.lock()) state->take_keyboard();
    };
    question.answers = {yes, no};
    look::ask(std::move(question));
}

// The row that takes over when this one goes, so that Delete can be pressed
// again: the one below, or the one above at the end of the list.
std::string FilesView::State::row_after(const std::string& path) {
    const std::vector<Tree::Row>& rows = tree.rows();
    const std::size_t place = tree.place_of(path).value_or(0);
    const auto stays = [&](const Tree::Row& row) { return row.entry && !is_inside(row.entry->path, path); };
    for (std::size_t i = place; i < rows.size(); ++i) {
        if (stays(rows[i])) return rows[i].entry->path;
    }
    for (std::size_t i = place; i-- > 0;) {
        if (stays(rows[i])) return rows[i].entry->path;
    }
    return {};
}

void FilesView::State::delete_now(const std::string& path) {
    // Now and not when it is done: the disk may be slow, and somebody may write
    // in a text again by then.
    take_keyboard();
    const std::string next = row_after(path);
    platform::in_background([path] { return platform::move_to_trash(path); },
                            [weak = weak_from_this(), path, next](const platform::Result<platform::Done>& result) {
                                const auto state = weak.lock();
                                if (!state) return;
                                if (!result) return look::say(result.reason(), true);
                                state->index.touched({path});
                                if (state->hooks.deleted) state->hooks.deleted(path);
                                state->choose(next, state->by_keyboard);
                            });
}

} // namespace guoi::project
