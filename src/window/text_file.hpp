// One open text: the words, their colours, the view, the suggestions and the
// help, and what the file on disk was like when it was last read or written.
#pragma once

#include "complete/completer.hpp"
#include "editor/document.hpp"
#include "editor/view.hpp"
#include "lsp/help.hpp"
#include "lsp/servers.hpp"
#include "syntax/syntax.hpp"
#include "window/content.hpp"
#include "window/indent.hpp"
#include "window/page.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace guoi::window {

class TextFile final : public Page, public std::enable_shared_from_this<TextFile> {
public:
    struct Hooks {
        std::function<void(TextFile&)> changed; // something was typed, undone or taken in
        std::function<void()> moved;            // the caret is somewhere else
        std::function<void(const lsp::Place&)> open;
        std::function<void(const std::string& title, const std::vector<lsp::Place>&)> choose;
        std::function<bool(const std::vector<lsp::FileEdit>&)> apply;
        std::function<void(float x, float y)> menu;
        std::function<void(int steps)> zoom;
    };
    struct Start {
        int number = 0;    // no other open text has it
        std::string path;  // empty for a new text
        TextContent content;
    };
    TextFile(Start start, lsp::Servers& servers, Hooks hooks);
    ~TextFile() override;
    TextFile(const TextFile&) = delete;
    TextFile& operator=(const TextFile&) = delete;

    [[nodiscard]] bamboo::Element build(bamboo::Ui& ui) override;
    void focus() override;
    [[nodiscard]] TextFile* text_file() override { return this; }

    [[nodiscard]] int number() const { return m_number; }
    [[nodiscard]] const std::string& path() const { return m_path; } // empty: never saved
    // Renamed, moved or saved under a new name. Another ending can mean another language.
    void set_path(std::string path);
    [[nodiscard]] const syntax::Language& language() const { return *m_language; }
    void set_language(const syntax::Language& language);
    [[nodiscard]] Indent indent() const { return m_indent; }
    [[nodiscard]] bool wraps() const { return m_wraps; }
    void set_wraps(bool wraps);
    // Takes over what the settings say.
    void apply_settings() override;
    [[nodiscard]] std::vector<keys::Command> commands() override; // of the code, the help and the suggestions

    [[nodiscard]] editor::Document& document() { return m_document; }
    [[nodiscard]] const text::Text& text() const { return m_document.text(); }
    [[nodiscard]] const syntax::Syntax& syntax() const { return m_tools->syntax; }
    [[nodiscard]] editor::View& view() { return m_tools->view; }
    [[nodiscard]] complete::Completer& completer() { return m_tools->completer; }
    [[nodiscard]] lsp::Help& help() { return m_tools->help; }
    void go_to(text::Range range);

    // ── The file on disk ──
    // True while the disk does not have this text.
    [[nodiscard]] bool unsaved() const { return m_missing_on_disk || m_document.unsaved(); }
    // True when the text itself was changed here since it was read or written.
    // A save that was refused changes nothing about that.
    [[nodiscard]] bool touched() const { return m_not_written || m_document.unsaved(); }
    // True when something was typed since the last try to save.
    [[nodiscard]] bool typed_since_try() const { return m_document.unsaved(); }
    [[nodiscard]] text::Format format() const { return m_format; }
    void set_format(text::Format format);
    [[nodiscard]] std::uint64_t stamp() const { return m_stamp; } // 0: no file yet
    [[nodiscard]] bool gone() const { return m_gone; }
    void set_rescued(); // typed before a crash or in a file that has another text now, and never written
    // Somebody deleted the file: the text here is now the only one. Or it is back.
    void set_gone(bool gone);
    // From here on the text counts as saved, but only when wrote() says so too.
    void begin_write();
    void wrote(std::uint64_t stamp);
    void could_not_write();
    [[nodiscard]] bool writing() const { return m_writing; }
    // The disk has something else, and that is what is wanted.
    void take_in(const TextContent& content);

private:
    // Made again when the language changes. The text itself stays.
    struct Tools {
        Tools(TextFile& owner, lsp::Servers& servers);
        syntax::Syntax syntax;
        editor::View view;
        complete::Completer completer;
        lsp::Help help;
    };
    void connect();
    void make_tools();
    void tell_everybody(const text::Text& now, const std::vector<text::Change>& changes);
    // Other parts know a text by its path; a new one gets a name nobody types.
    [[nodiscard]] std::string words_name() const;

    int m_number;
    std::string m_path;
    lsp::Servers& m_servers;
    Hooks m_hooks;
    const syntax::Language* m_language;
    Indent m_indent;
    bool m_wraps = false;
    text::Format m_format;
    std::uint64_t m_stamp;
    bool m_missing_on_disk = false;
    bool m_not_written = false; // something typed here was in a save that did not work, or a crash came first
    bool m_writing = false;
    bool m_gone = false;
    bool m_had_keyboard = false; // when it was drawn the last time
    editor::Document m_document;
    std::unique_ptr<Tools> m_tools;
};

} // namespace guoi::window
