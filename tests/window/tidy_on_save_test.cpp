// "Tidy up the code when a file is saved": another program does that, so there
// is a moment between Ctrl+S and the write, and people press keys in it.
#include "lsp/fake_server.hpp"
#include "lsp/own_folder.hpp"
#include "platform/tasks.hpp"
#include "settings/settings.hpp"
#include "window/desk.hpp"

#include <doctest/doctest.h>

#include <chrono>
#include <functional>
#include <string>
#include <thread>
#include <vector>

using namespace guoi;
using window::TextFile;

namespace {

const auto kSkip = doctest::skip(!test::FakeServer::possible());

// Settings of its own with that one switched on, and a program that takes away
// the blanks at the ends of lines.
class TidyDesk {
public:
    TidyDesk() {
        settings::load();
        settings::change([](settings::Settings& now) { now.format_on_save = true; });
    }
    ~TidyDesk() {
        settings::change([](settings::Settings& now) { now.format_on_save = false; });
        settings::finish();
    }
    TidyDesk(const TidyDesk&) = delete;
    TidyDesk& operator=(const TidyDesk&) = delete;

    // The server is a real program, so waiting for it takes real time.
    bool until(const std::function<bool()>& reached) {
        for (int i = 0; i < 2500; ++i) {
            platform::settle();
            if (reached()) return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    }
    TextFile& open_ready() {
        TextFile& file = desk.open(desk.folder.write("a.py", "one = 1  \n"));
        REQUIRE(until([&] { return desk.servers.info(file.language()).state == lsp::State::ready; }));
        return file;
    }

private:
    [[nodiscard]] std::vector<lsp::Recipe> smart_help() const {
        lsp::Recipe recipe;
        recipe.id = recipe.home = "clever";
        recipe.name = "Clever";
        recipe.languages = {"python"};
        recipe.program = m_server.words("clever");
        return {recipe};
    }

    test::OwnFolder m_own;
    test::Variable m_config{"XDG_CONFIG_HOME", m_own.path().string()};
    test::Variable m_data{"XDG_DATA_HOME", m_own.path().string()};
    test::FakeServer m_server;

public:
    test::Desk desk{smart_help()};
};

} // namespace

TEST_CASE("Ctrl+S twice while a text is tidied up saves it, and asks nothing" * kSkip) {
    TidyDesk tidy;
    TextFile& file = tidy.open_ready();
    test::Desk::type(file, "two = 2  \n");
    bool saved = false;
    tidy.desk.saver.save(file);
    tidy.desk.saver.save(file, [&saved](bool done) { saved = done; });
    CHECK(tidy.until([&saved] { return saved; }));
    CHECK(tidy.desk.questions.empty());
    CHECK_FALSE(file.unsaved());
    CHECK(tidy.desk.folder.read("a.py") == "two = 2\none = 1\n");
}

TEST_CASE("closing while a text is tidied up waits for the disk and does not ask" * kSkip) {
    TidyDesk tidy;
    TextFile& file = tidy.open_ready();
    test::Desk::type(file, "two = 2  \n");
    tidy.desk.saver.save(file);
    test::Desk::type(file, "three = 3\n"); // typed before the write, so it goes with it
    tidy.desk.closing.close({tidy.desk.files.tabs().current()->id});
    CHECK(tidy.desk.questions.empty());
    CHECK(tidy.until([&tidy] { return tidy.desk.tab_names().empty(); }));
    CHECK(tidy.desk.questions.empty());
    CHECK(tidy.desk.folder.read("a.py") == "two = 2  \nthree = 3\none = 1  \n");
}
