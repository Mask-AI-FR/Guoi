#include "lsp/servers_view.hpp"

#include "lsp/offers.hpp"
#include "look/widgets.hpp"

#include <algorithm>
#include <functional>
#include <string>
#include <utility>

namespace guoi::lsp {

using bamboo::div;
using bamboo::Element;
using bamboo::px;
using bamboo::Ui;
using look::tokens;

// ── the status bar ──────────────────────────────────────────────────────────

namespace {

struct Notice {
    std::string words;
    std::string_view icon;
    std::string tip;
    std::function<void()> click; // may be empty
};

void ask_to_stop(Servers& servers, const Info& info, const std::string& language) {
    look::Question question;
    question.title = "Stop getting smart help for " + language + "?";
    look::Button stop{.words = "Stop"};
    stop.click = servers.later([id = info.id](Servers& there) { there.remove(id); });
    question.answers = {look::Button{.words = "Go on", .main = true}, std::move(stop)};
    look::ask(std::move(question));
}

// Only what somebody would wonder about: errors that do not come yet, or not at all.
std::optional<Notice> notice_at_work(Servers& servers, const syntax::Language& language, const Info& info) {
    if (trouble_is_new(info)) {
        return Notice{"Smart help for " + language.name + " reports a problem", "AlertTriangle", "What it says", [&servers, &language, info] { show_trouble(servers, language, info); }};
    }
    if (!info.busy) return std::nullopt;
    const std::string part = info.percent < 0 ? "" : ", " + std::to_string(info.percent) + " %";
    return Notice{"Smart help is busy" + part, "ArrowSync", info.detail, {}};
}

std::optional<Notice> notice_for(Ui& ui, Servers& servers, const syntax::Language& language, const Info& info) {
    const std::string& name = language.name;
    const bool can_help = !info.install.empty() || !info.elsewhere.empty();
    switch (info.state) {
    case State::missing:
        if (!can_help || was_refused(info)) return std::nullopt;
        if (!info.detail.empty()) return Notice{"Smart help for " + name + " could not be installed", "AlertTriangle", "What happened", [&servers, info, name, &ui] { ask_to_install(servers, info, name, &ui); }};
        return Notice{"Get smart help for " + name, "ArrowDownload", "Errors, suggestions and explanations", [&servers, info, name, &ui] { ask_to_install(servers, info, name, &ui); }};
    case State::asks:
        if (was_refused(info)) return std::nullopt;
        return Notice{"Start smart help for " + name, "Lightbulb", "It waits for your yes", [&servers, info, name] { ask_to_trust(servers, info, name); }};
    case State::installing: return Notice{info.detail, "ArrowDownload", "Smart help for " + name, [&servers, info, name] { ask_to_stop(servers, info, name); }};
    case State::failed: return Notice{"Smart help for " + name + " stopped", "AlertTriangle", "What happened", [&servers, &language, info] { ask_to_start_again(servers, language, info); }};
    case State::starting: case State::ready: return notice_at_work(servers, language, info);
    case State::none: case State::off: return std::nullopt;
    }
    return std::nullopt;
}

} // namespace

std::optional<Element> server_line(Ui& ui, Servers& servers, const syntax::Language& language) {
    const std::optional<Notice> notice = notice_for(ui, servers, language, servers.info(language));
    if (!notice) return std::nullopt;
    // The same measures as the other parts of the bar.
    Element out = div().flex_row().items_center().gap(6).h(px(21)).px(6).rounded(6).shrink(0);
    out.child(look::icon(notice->icon, 14, tokens().soft));
    out.child(look::label(notice->words, tokens().soft, look::kSmallText));
    look::tip(ui, out, notice->tip);
    if (!notice->click) return out;
    out.on_click(notice->click).cursor(bamboo::Cursor::Hand).press_keeps_focus();
    bamboo::Style over = out.style();
    over.bg = tokens().raise;
    return out.hover_style(over);
}

} // namespace guoi::lsp
