// All servers with their state, for the settings.
#include "lsp/offers.hpp"
#include "lsp/servers_view.hpp"
#include "look/widgets.hpp"
#include "syntax/language.hpp"

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace guoi::lsp {

namespace {

using bamboo::div;
using bamboo::Element;
using bamboo::px;
using bamboo::Ui;
using look::tokens;

constexpr float kIcon = 16;
constexpr float kGap = 12;
constexpr std::size_t kMostNames = 4;

Element wrapped(std::string_view words, bamboo::Color colour, float size) {
    return look::label(words, colour, size).text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(1.4f).min_w(px(0));
}

// "C, C++, Objective-C and 3 more"
std::string joined(const std::vector<std::string>& names) {
    std::string out;
    const std::size_t shown = names.size() > kMostNames ? kMostNames - 1 : names.size();
    for (std::size_t i = 0; i < shown; ++i) out += (i == 0 ? "" : ", ") + names[i];
    return shown == names.size() ? out : out + " and " + std::to_string(names.size() - shown) + " more";
}

// A file that has the drawing of this language.
std::string file_like(const std::string& name) {
    const std::vector<syntax::Language>& all = syntax::languages();
    const auto found = std::find_if(all.begin(), all.end(), [&name](const syntax::Language& language) { return language.name == name; });
    if (found == all.end()) return "x";
    if (!found->endings.empty()) return "x" + found->endings.front();
    return found->file_names.empty() ? "x" : found->file_names.front();
}

struct Line {
    std::string words;
    bool wrong = false;
    look::Button button;
};

// `info.state` is about the server at work in this project; without one it only
// matters whether it is there.
Line line_for(Ui& ui, Servers& servers, const Info& info) {
    const std::string language = info.languages.empty() ? info.server : info.languages.front();
    const auto act = [&servers, id = info.id](void (Servers::*what)(const std::string&)) { return [&servers, id, what] { (servers.*what)(id); }; };
    const look::Button remove{.words = "Remove", .click = act(&Servers::remove)};
    const std::string version = info.server + (info.version.empty() || !info.ours ? "" : " " + info.version);
    if (info.state == State::installing) return {info.detail, false, {.words = "Stop", .click = act(&Servers::remove)}};
    if (info.state == State::failed) return {info.detail, true, {.words = "Start again", .click = act(&Servers::restart)}};
    if (info.state == State::asks) {
        return {version + " waits for your yes, because it runs parts of this project", false, {.words = "Start", .click = [&servers, info, language] { ask_to_trust(servers, info, language); }}};
    }
    if (info.ours) return {version, false, remove};
    if (info.found) return {version + ", found on this computer", false, {}};
    if (!info.needs.empty() && !info.install.empty()) return {info.server + " needs " + info.needs + ", which is not on this computer", false, {}};
    if (info.install.empty()) return {info.elsewhere, false, {}};
    // The question before the first download also says what it may load later.
    const bool quiet = info.note.empty();
    look::Button install{.words = info.detail.empty() ? "Install" : "Try again"};
    install.click = quiet ? std::function<void()>(act(&Servers::install)) : [&servers, info, language, &ui] { ask_to_install(servers, info, language, &ui); };
    return {info.detail.empty() ? info.install : info.detail, !info.detail.empty(), std::move(install)};
}

Element server_row(Ui& ui, Servers& servers, const Info& info) {
    Line line = line_for(ui, servers, info);
    const std::string names = joined(info.languages);
    Element words = div().flex_col().grow().min_w(px(0)).gap(1);
    words.child(look::label(names, tokens().text));
    words.child(wrapped(line.words, line.wrong ? tokens().warning : tokens().soft, look::kSmallText));
    Element out = div().flex_row().items_center().gap(kGap).py(8).shrink(0);
    out.child(look::file_icon(file_like(info.languages.empty() ? "" : info.languages.front()), kIcon).shrink(0));
    out.child(std::move(words));
    if (line.button.words.empty()) return out;
    line.button.small = true;
    line.button.tip = line.button.words + ": " + names; // also what tells the buttons apart for the keyboard
    return out.child(look::button(ui, line.button));
}

Element group(Ui& ui, Servers& servers, const std::vector<Info>& all, bool from_guoi) {
    Element out = div().flex_col().shrink(0);
    bool first = true;
    for (const Info& info : all) {
        if (info.install.empty() == from_guoi) continue;
        if (!std::exchange(first, false)) out.child(look::line_between());
        out.child(server_row(ui, servers, info));
    }
    return out;
}

} // namespace

Element servers_page(Ui& ui, Servers& servers) {
    const std::vector<Info> all = servers.all();
    // The settings put "Smart help" above it.
    Element out = div().flex_col().gap(8).shrink(0);
    out.child(wrapped("It finds errors, suggests names and explains code. Each language needs a small program for that. Guoi brings one only when you press Install.", tokens().soft, look::kTextSize));
    out.child(group(ui, servers, all, true));
    Element elsewhere = div().flex_col().gap(3).shrink(0).pt(12);
    elsewhere.child(look::label("From elsewhere", tokens().text).font_weight(bamboo::FontWeight::Medium));
    elsewhere.child(wrapped("These come with the tools of their language. Guoi uses them once they are on this computer.", tokens().soft, look::kTextSize));
    return out.child(std::move(elsewhere)).child(group(ui, servers, all, false));
}

} // namespace guoi::lsp
