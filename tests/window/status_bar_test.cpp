// The line at the bottom in windows of all widths: what gives way, and in which
// order. Only the line itself, with long words in every part.
#include "window/status_bar.hpp"

#include "look/widgets.hpp"
#include "support/seen.hpp"
#include "support/stage.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace guoi;

namespace {

constexpr const char* kHelp = "Get smart help for TypeScript React";
constexpr const char* kLanguage = "TypeScript React";
constexpr const char* kChanges = "12 files changed";
constexpr const char* kProblems = "12 problems";
constexpr const char* kPlace = "Line 128, column 34";
constexpr const char* kLongBranch = "feature/the-basket-remembers-what-was-in-it-when-the-page-is-closed";
constexpr int kHeight = 300;
constexpr float kMiddle = kHeight - 15; // of the line

struct Seen {
    std::string words;
    float left = 0;
    float right = 0;
};

class Screen {
public:
    explicit Screen(std::string branch) : m_branch(std::move(branch)) {
        look::close_overlays();
        m_stage = std::make_unique<test::Stage>([this](bamboo::Ui& ui) { return view(ui); }, 1280, kHeight);
    }
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;

    [[nodiscard]] bool works() const { return m_stage->works(); }
    [[nodiscard]] int helped() const { return m_helped; }
    void make_wide(int width) { m_stage->resize(width, kHeight); }
    void click_at(float x) { m_stage->click(x, kMiddle); }
    void rest_at(float x) {
        m_stage->hover(x, 40);
        m_stage->wait(1);
        m_stage->hover(x, kMiddle);
        m_stage->wait(1);
    }
    // Every text, from left to right.
    [[nodiscard]] std::vector<Seen> seen() const {
        std::vector<Seen> out;
        const bamboo::Frame& frame = bamboo::detail::frame();
        for (const test::SeenText& text : test::seen_texts(frame)) {
            const bamboo::Rect place = frame.node(text.id).rect;
            out.push_back({text.words, place.x, place.x + place.w});
        }
        return out;
    }
    // How many say exactly this.
    [[nodiscard]] int count(std::string_view words) const {
        const std::vector<Seen> all = seen();
        return static_cast<int>(std::ranges::count_if(all, [&](const Seen& one) { return one.words == words; }));
    }
    [[nodiscard]] Seen find(std::string_view words) const {
        for (const Seen& one : seen()) {
            if (one.words == words) return one;
        }
        return {};
    }

private:
    bamboo::Element view(bamboo::Ui& ui) {
        window::StatusBar bar;
        bar.branch = window::StatusPart{.words = m_branch, .icon = "BranchFork2", .tip = "Branches"};
        bar.changes = window::StatusPart{.words = kChanges};
        bar.problems = window::StatusPart{.words = kProblems};
        bar.smart_help = window::StatusPart{.words = kHelp, .icon = "ArrowDownload", .tip = "Errors and suggestions", .click = [this](float) { ++m_helped; }};
        bar.place = window::StatusPart{.words = kPlace};
        bar.language = window::StatusPart{.words = kLanguage};
        // Inside a thin line, as in the window.
        bamboo::Element root = bamboo::div().flex_col().size_full().border(1, look::tokens().edge);
        root.child(bamboo::spacer()).child(window::status_bar(ui, std::move(bar))).child(look::overlays(ui));
        return root;
    }

    std::string m_branch;
    int m_helped = 0;
    std::unique_ptr<test::Stage> m_stage;
};

} // namespace

TEST_CASE("nothing at the bottom crosses the edge or lies over its neighbour, however narrow the window is") {
    for (const char* branch : {"main", kLongBranch}) {
        Screen screen(branch);
        if (!screen.works()) return;
        for (const int width : {1280, 900, 700, 640, 560, 420, 340, 280, 200}) {
            screen.make_wide(width);
            float end = 0;
            for (const Seen& part : screen.seen()) {
                INFO(part.words << " from " << part.left << " to " << part.right << " in a window of " << width << ", with the branch " << branch);
                CHECK(part.left >= end);
                CHECK(part.right <= static_cast<float>(width) - 8);
                end = part.right;
            }
            CHECK(end > 0);
        }
    }
}

TEST_CASE("in a narrow window the words of the smart help go first, then the language, then the changes") {
    Screen screen("main");
    if (!screen.works()) return;
    std::map<std::string, int> gone; // from which width on, on the way from wide to narrow
    for (int width = 1280; width >= 420; width -= 20) {
        screen.make_wide(width);
        for (const char* words : {kHelp, kLanguage, kChanges, kProblems, kPlace, "main"}) {
            if (screen.count(words) == 0) gone.try_emplace(words, width);
        }
    }
    REQUIRE(gone.contains(kHelp));
    REQUIRE(gone.contains(kLanguage));
    REQUIRE(gone.contains(kChanges));
    CHECK(gone[kHelp] > gone[kLanguage]);
    CHECK(gone[kLanguage] > gone[kChanges]);
    for (const char* words : {kProblems, kPlace, "main"}) {
        CAPTURE(words);
        CHECK_FALSE(gone.contains(words));
    }
}

TEST_CASE("smart help that lost its words says them when the pointer rests on its icon, and still works") {
    Screen screen("main");
    if (!screen.works()) return;
    screen.make_wide(640);
    REQUIRE(screen.count(kHelp) == 0);
    const float icon = screen.find(kPlace).left - 25; // right before the line and column
    screen.rest_at(icon);
    CHECK(screen.count(kHelp) == 1);
    screen.click_at(icon);
    CHECK(screen.helped() == 1);
}

TEST_CASE("a very long name of a branch ends in dots before anything else has to go, and its tip says all of it") {
    Screen screen(kLongBranch);
    if (!screen.works()) return;
    const float needed = look::room_for(kLongBranch, look::kSmallText).width;
    const auto width_of_branch = [&] { return screen.find(kLongBranch).right - screen.find(kLongBranch).left; };
    CHECK(width_of_branch() >= needed);
    screen.rest_at(60);
    CHECK(screen.count("Branches") == 1);

    screen.make_wide(1000);
    CHECK(width_of_branch() < needed);
    for (const char* words : {kHelp, kLanguage, kChanges, kProblems, kPlace}) {
        CAPTURE(words);
        CHECK(screen.count(words) == 1);
    }
    screen.rest_at(60);
    CHECK(screen.count(kLongBranch) == 2); // in the line, and in the tip
}
