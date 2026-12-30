#include "window/text_file.hpp"

#include "platform/tasks.hpp"
#include "settings/settings.hpp"

#include <algorithm>
#include <filesystem>
#include <iterator>
#include <string_view>

namespace guoi::window {

namespace {

// Prose has long lines and nobody scrolls sideways to read.
bool is_prose(const syntax::Language& language) { return language.id == "markdown" || language.id == "plaintext"; }

const syntax::Language* language_of(const std::string& path, const text::Text& text) {
    const std::filesystem::path file = path;
    const std::string first_line(text.line(0));
    return &syntax::language_for(file, first_line);
}

} // namespace

TextFile::Tools::Tools(TextFile& owner, lsp::Servers& servers)
    : syntax(*owner.m_language, [] { platform::repaint(); }),
      // One name for every view this text ever gets. The window keeps the
      // keyboard and the place in the text under it: with a new name the first
      // save of a text took both away, because its ending says the language.
      view("text-" + std::to_string(owner.m_number), owner.m_document, syntax),
      completer(view, owner.m_document, *owner.m_language, owner.words_name()),
      help(view, owner.m_document, servers, *owner.m_language, owner.m_path,
           {owner.m_hooks.open, owner.m_hooks.choose, owner.m_hooks.apply}) {
    syntax.reset(owner.m_document.text());
    completer.add(servers.suggestions());
}

TextFile::TextFile(Start start, lsp::Servers& servers, Hooks hooks)
    : m_number(start.number), m_path(std::move(start.path)), m_servers(servers), m_hooks(std::move(hooks)),
      m_language(language_of(m_path, start.content.loaded.text)),
      m_indent(guess_indent(start.content.loaded.text, {m_language->tabs, m_language->indent})),
      m_wraps(is_prose(*m_language)), m_format(start.content.loaded.format), m_stamp(start.content.stamp),
      m_document(start.content.loaded.text) {
    make_tools();
    m_document.listen([this](const text::Text& now, const std::vector<text::Change>& changes) { tell_everybody(now, changes); });
    complete::remember_words(words_name(), m_document.text());
    if (!m_path.empty()) m_servers.opened(m_path, *m_language, m_document.text());
}

TextFile::~TextFile() {
    // The help and the view speak to the servers and the text until they are gone.
    m_tools.reset();
    complete::forget_words(words_name());
    if (!m_path.empty()) m_servers.closed(m_path);
}

std::string TextFile::words_name() const { return m_path.empty() ? "new text " + std::to_string(m_number) : m_path; }

void TextFile::make_tools() {
    m_tools.reset();
    m_tools = std::make_unique<Tools>(*this, m_servers);
    connect();
    apply_settings();
}

void TextFile::connect() {
    Tools& tools = *m_tools;
    // The list of suggestions wants arrows and Enter before anybody else.
    tools.view.before_key = [&tools](int key, int mods) { return tools.completer.before_key(key, mods) || tools.help.before_key(key, mods); };
    tools.view.on_typed = [&tools](std::string_view typed) {
        tools.completer.on_typed(typed);
        tools.help.on_typed(typed);
    };
    tools.view.on_moved = [this, &tools] {
        tools.completer.on_moved();
        tools.help.on_moved();
        m_hooks.moved();
    };
    tools.view.on_rest = [&tools](text::Position at) { tools.help.on_rest(at); };
    tools.view.on_leave = [&tools] { tools.help.on_leave(); };
    tools.view.on_follow = [&tools](text::Position at) { tools.help.on_follow(at); };
    tools.view.on_menu = m_hooks.menu;
    tools.view.on_zoom = m_hooks.zoom;
}

void TextFile::tell_everybody(const text::Text& now, const std::vector<text::Change>& changes) {
    m_tools->syntax.changed(now, changes);
    if (!m_path.empty()) m_servers.changed(m_path, now, changes);
    complete::remember_words(words_name(), now);
    m_hooks.changed(*this);
}

bamboo::Element TextFile::build(bamboo::Ui& ui) {
    const bool has_keyboard = m_tools->view.focused();
    // Only when it goes: "Show suggestions" in the list of commands opens them
    // a moment before the code has the keyboard again.
    if (std::exchange(m_had_keyboard, has_keyboard) && !has_keyboard) {
        m_tools->completer.close();
        m_tools->help.close();
    }
    return m_tools->view.build(ui);
}
void TextFile::focus() { m_tools->view.focus(); }

std::vector<keys::Command> TextFile::commands() {
    std::vector<keys::Command> out = m_tools->view.commands();
    std::ranges::move(m_tools->help.commands(), std::back_inserter(out));
    std::ranges::move(m_tools->completer.commands(), std::back_inserter(out));
    return out;
}

void TextFile::set_path(std::string path) {
    if (path == m_path) return;
    complete::forget_words(words_name());
    if (!m_path.empty()) m_servers.closed(m_path);
    m_path = std::move(path);
    const syntax::Language* language = language_of(m_path, m_document.text());
    if (language != m_language) {
        m_language = language;
        m_indent = guess_indent(m_document.text(), {language->tabs, language->indent});
        make_tools();
    } else {
        m_tools->completer.set_path(words_name());
        m_tools->help.set_path(m_path);
    }
    complete::remember_words(words_name(), m_document.text());
    if (!m_path.empty()) m_servers.opened(m_path, *m_language, m_document.text());
}

void TextFile::set_language(const syntax::Language& language) {
    if (&language == m_language) return;
    if (!m_path.empty()) m_servers.closed(m_path);
    m_language = &language;
    m_indent = guess_indent(m_document.text(), {language.tabs, language.indent});
    make_tools();
    if (!m_path.empty()) m_servers.opened(m_path, language, m_document.text());
}

void TextFile::set_wraps(bool wraps) {
    m_wraps = wraps;
    apply_settings();
}

void TextFile::apply_settings() {
    const settings::Settings& now = settings::current();
    m_tools->view.set_options({.font_size = now.code_size,
                               .tab_size = m_indent.size,
                               .tabs = m_indent.tabs,
                               .close_brackets = now.close_brackets,
                               .wrap = m_wraps});
    m_tools->completer.set_automatic(now.suggestions);
    m_tools->help.set_indent(m_indent.size, m_indent.tabs);
}

void TextFile::go_to(text::Range range) { m_tools->view.select(range); }

// The file may have changed since the crash. A text that looks as if nobody
// touched it would give way to what the disk has now.
void TextFile::set_rescued() {
    m_not_written = true;
    m_missing_on_disk = true;
}

void TextFile::set_format(text::Format format) {
    m_format = format;
    m_missing_on_disk = true;
}

void TextFile::set_gone(bool gone) {
    m_gone = gone;
    if (gone) m_missing_on_disk = true;
}

void TextFile::begin_write() {
    m_writing = true;
    m_missing_on_disk = true;
    // Without this a refused save looks like a text nobody touched, and the
    // next change on disk would take its place.
    m_not_written = touched();
    m_document.mark_saved();
}

void TextFile::wrote(std::uint64_t stamp) {
    m_writing = false;
    m_not_written = false;
    m_missing_on_disk = false;
    m_gone = false;
    m_stamp = stamp;
}

void TextFile::could_not_write() { m_writing = false; }

void TextFile::take_in(const TextContent& content) {
    m_format = content.loaded.format;
    m_stamp = content.stamp;
    m_gone = false;
    m_not_written = false;
    m_missing_on_disk = false;
    m_document.replace_all(content.loaded.text);
}

} // namespace guoi::window
