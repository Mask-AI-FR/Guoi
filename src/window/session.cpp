#include "window/session.hpp"

#include "json/json.hpp"
#include "platform/files.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <string_view>
#include <system_error>
#include <utility>

namespace guoi::window {

namespace {

constexpr std::uintmax_t kLargest = 4u << 20;
constexpr std::array<std::string_view, 4> kViews = {"files", "search", "changes", "problems"};

// Always the same for one path, on every computer.
std::uint64_t print_of(std::string_view text) {
    std::uint64_t hash = 14695981039346656037ull;
    for (const char c : text) hash = (hash ^ static_cast<unsigned char>(c)) * 1099511628211ull;
    return hash;
}

bool is_file(const std::string& path) {
    std::error_code error;
    return std::filesystem::is_regular_file(path, error);
}

int line_from_json(const json::Value& value) { return static_cast<int>(std::clamp<std::int64_t>(value.as_int(-1), -1, 1 << 30)); }

json::Value place_to_json(text::Position at) { return json::Value::array({at.line, at.column}); }

text::Position place_from_json(const json::Value& value) {
    const json::Array& numbers = value.items();
    if (numbers.size() != 2) return {};
    const auto number = [](const json::Value& one) { return static_cast<int>(std::clamp<std::int64_t>(one.as_int(), 0, 1 << 30)); };
    return {number(numbers[0]), number(numbers[1])};
}

json::Value layout_to_json(const Layout& layout) {
    return json::Value::object({{"view", kViews[static_cast<std::size_t>(layout.view)]},
                                {"side", layout.side},
                                {"side_width", static_cast<int>(layout.side_width)},
                                {"terminal", layout.terminal},
                                {"terminal_height", static_cast<int>(layout.terminal_height)}});
}

Layout layout_from_json(const json::Value& value) {
    Layout out;
    const auto view = std::ranges::find(kViews, value["view"].as_string());
    if (view != kViews.end()) out.view = static_cast<SideView>(view - kViews.begin());
    out.side = value["side"].as_bool(true);
    out.terminal = value["terminal"].as_bool();
    // Whatever is written there: the window makes it fit when it draws.
    out.side_width = static_cast<float>(value["side_width"].as_number(kSideWidth));
    out.terminal_height = static_cast<float>(value["terminal_height"].as_number(kTerminalHeight));
    return out;
}

} // namespace

std::filesystem::path session_file(const std::filesystem::path& state_folder, const std::string& root) {
    std::array<char, 20> print{};
    std::snprintf(print.data(), print.size(), "%016llx", static_cast<unsigned long long>(print_of(root)));
    const std::string name = std::filesystem::path(root).filename().string();
    return state_folder / "sessions" / (name + "-" + print.data() + ".json");
}

Session read_session(const std::filesystem::path& file) {
    Session out;
    const platform::Result<std::string> bytes = platform::read_file(file, kLargest);
    if (!bytes) return out;
    const std::optional<json::Value> value = json::parse(*bytes);
    if (!value) return out;
    const auto shown = (*value)["shown"].as_int();
    std::int64_t place = 0;
    for (const json::Value& one : (*value)["tabs"].items()) {
        SessionTab tab{one["path"].as_string(), one["guest"].as_bool(), {place_from_json(one["from"]), place_from_json(one["to"])},
                       line_from_json(one["top"])};
        const bool was_shown = place++ == shown;
        if (!is_file(tab.path)) continue;
        if (was_shown) out.shown = static_cast<int>(out.tabs.size());
        out.tabs.push_back(std::move(tab));
    }
    for (const json::Value& one : (*value)["lately"].items()) {
        if (is_file(one.as_string())) out.lately.push_back(one.as_string());
    }
    if ((*value)["layout"].is_object()) out.layout = layout_from_json((*value)["layout"]);
    out.run = {(*value)["run"].as_string(), (*value)["run_open_file"].as_bool()};
    return out;
}

void write_session(const std::filesystem::path& file, const Session& session) {
    json::Array tabs;
    for (const SessionTab& tab : session.tabs) {
        tabs.push_back(json::Value::object({{"path", tab.path},
                                            {"guest", tab.guest},
                                            {"from", place_to_json(tab.at.start)},
                                            {"to", place_to_json(tab.at.end)},
                                            {"top", tab.top}}));
    }
    json::Array lately;
    for (const std::string& path : session.lately) lately.emplace_back(path);
    const json::Value value = json::Value::object({{"tabs", std::move(tabs)},
                                                   {"shown", session.shown},
                                                   {"layout", layout_to_json(session.layout.value_or(Layout{}))},
                                                   {"lately", std::move(lately)},
                                                   {"run", session.run.command},
                                                   {"run_open_file", session.run.open_file}});
    (void)platform::write_private_file(file, json::dump(value, 1) + "\n");
}

} // namespace guoi::window
